#ifdef BH_AGENT

#include "Sampler.h"

#include <TlHelp32.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>

#include "FrameRecorder.h"
#include "nlohmann/json.hpp"

#pragma comment(lib, "winmm.lib")

using nlohmann::json;

namespace Agent {
namespace Sampler {

namespace {

// The return addresses kept of one stack, innermost first.
constexpr DWORD kStackWords = 96;
// How far up its stack a thread is read for them. The game's functions keep
// buffers on the stack, and the calls that led to a load are far above it.
constexpr size_t kStackRead = 6144;
// Half a minute of two busy threads. The samples are kept in memory until the
// sampling ends: a thread stopped mid-write must not be waited on for a file.
constexpr size_t kMaxSamples = 60000;
// How many rounds of samples pass between looks for threads started since.
constexpr int kRoundsPerThreadList = 32;
// Being stopped and started for a sample costs a thread about this many cycles
// of its own, so one that has used no more has not run.
constexpr ULONG64 kSampleCycles = 60000;

#pragma pack(push, 4)
struct Sample {
	double ms;
	DWORD thread;
	DWORD ran;
	DWORD eip;
	DWORD esp;
	DWORD ebp;
	DWORD words;
	DWORD stack[kStackWords];
};
#pragma pack(pop)

struct Watched {
	DWORD id;
	HANDLE handle;
	ULONG64 cycles;
};

// A section of a module that holds code.
struct Code {
	DWORD start;
	DWORD end;
};

std::atomic<bool> sampling(false);
std::atomic<DWORD> gameThread(0);
std::thread sampler;
std::string folder;

// The sampler's, and Stop's once the sampler has ended.
Sample* samples = nullptr;
size_t taken = 0;
std::vector<Watched> watched;
// In address order.
std::vector<Code> code;
DWORD stackRead[kStackRead];

// ntdll's walk over the threads of one process. A snapshot of threads is of
// every thread on the machine, and takes long enough to leave a hole in the
// samples each time it is made.
typedef LONG (NTAPI* NextThread)(HANDLE process, HANDLE thread, ACCESS_MASK access, ULONG attributes, ULONG flags,
	PHANDLE next);

void ListThreads() {
	static NextThread nextThread = (NextThread)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtGetNextThread");
	if (!nextThread)
		return;
	const ACCESS_MASK access = THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION;
	// The walk goes on from the handle it gave last, so a handle that is not
	// kept is closed once the walk is past it.
	HANDLE thread = NULL;
	bool kept = true;
	HANDLE next = NULL;
	while (nextThread(GetCurrentProcess(), thread, access, 0, 0, &next) >= 0) {
		if (!kept)
			CloseHandle(thread);
		thread = next;
		DWORD id = GetThreadId(thread);
		kept = id != GetCurrentThreadId();
		for (const Watched& one : watched)
			kept = kept && one.id != id;
		if (kept)
			watched.push_back({id, thread, 0});
	}
	if (!kept)
		CloseHandle(thread);
}

void ListCode() {
	code.clear();
	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
	if (snapshot == INVALID_HANDLE_VALUE)
		return;
	MODULEENTRY32 entry = {sizeof(entry)};
	for (BOOL more = Module32First(snapshot, &entry); more; more = Module32Next(snapshot, &entry)) {
		const BYTE* base = entry.modBaseAddr;
		const IMAGE_DOS_HEADER* dos = (const IMAGE_DOS_HEADER*)base;
		const IMAGE_NT_HEADERS* nt = (const IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
		const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
		for (WORD i = 0; i < nt->FileHeader.NumberOfSections; i++, section++) {
			if (section->Characteristics & IMAGE_SCN_MEM_EXECUTE) {
				DWORD start = (DWORD)base + section->VirtualAddress;
				code.push_back({start, start + section->Misc.VirtualSize});
			}
		}
	}
	CloseHandle(snapshot);
	std::sort(code.begin(), code.end(), [](const Code& a, const Code& b) { return a.start < b.start; });
}

// Whether the address is where a call returns to: in code, with a call
// instruction ending just before it.
bool AfterCall(DWORD address) {
	size_t low = 0, high = code.size();
	while (low < high) {
		size_t middle = (low + high) / 2;
		if (code[middle].end <= address)
			low = middle + 1;
		else
			high = middle;
	}
	if (low == code.size() || address < code[low].start + 7)
		return false;
	const BYTE* b = (const BYTE*)address;
	if (b[-5] == 0xE8)
		return true;
	// FF /2 in each of its lengths: register or [register], +disp8, +disp32 or
	// an absolute address, and the same with a scaled index.
	if (b[-2] == 0xFF && (b[-1] & 0x38) == 0x10 && (b[-1] & 0xC0) != 0x40 && (b[-1] & 0xC0) != 0x80
			&& (b[-1] & 0xC7) != 0x04 && (b[-1] & 0xC7) != 0x05)
		return true;
	if (b[-3] == 0xFF && ((b[-2] & 0xF8) == 0x50 || b[-2] == 0x14))
		return true;
	if (b[-6] == 0xFF && (b[-5] == 0x15 || (b[-5] & 0xF8) == 0x90))
		return true;
	if (b[-4] == 0xFF && b[-3] == 0x54)
		return true;
	return b[-7] == 0xFF && b[-6] == 0x94;
}

// Between the thread's stopping and its going on nothing here may take a lock
// the thread could hold, the heap's above all: only the kernel is asked.
void Take(Watched& thread, bool ran) {
	if (SuspendThread(thread.handle) == (DWORD)-1)
		return;
	CONTEXT context;
	context.ContextFlags = CONTEXT_CONTROL;
	if (GetThreadContext(thread.handle, &context)) {
		Sample& sample = samples[taken++];
		sample.ms = FrameRecorder::Now();
		sample.thread = thread.id;
		sample.ran = ran;
		sample.eip = context.Eip;
		sample.esp = context.Esp;
		sample.ebp = context.Ebp;
		sample.words = 0;
		// As much as lies between the stack pointer and the end of its region,
		// which for a stack is its base.
		MEMORY_BASIC_INFORMATION region;
		if (VirtualQuery((LPCVOID)context.Esp, &region, sizeof(region)) && region.State == MEM_COMMIT) {
			size_t left = (size_t)region.BaseAddress + region.RegionSize - context.Esp;
			size_t bytes = min(left, sizeof(stackRead)) & ~(sizeof(DWORD) - 1);
			SIZE_T read = 0;
			if (ReadProcessMemory(GetCurrentProcess(), (LPCVOID)context.Esp, stackRead, bytes, &read)) {
				for (size_t i = 0; i < read / sizeof(DWORD) && sample.words < kStackWords; i++) {
					if (AfterCall(stackRead[i]))
						sample.stack[sample.words++] = stackRead[i];
				}
			}
		}
	}
	ResumeThread(thread.handle);
}

void Run() {
	// Once: a return address into a module loaded later is not kept.
	ListCode();
	timeBeginPeriod(1);
	for (int round = 0; sampling && taken < kMaxSamples; round++) {
		if (round % kRoundsPerThreadList == 0)
			ListThreads();
		for (Watched& thread : watched) {
			ULONG64 cycles = 0;
			if (!QueryThreadCycleTime(thread.handle, &cycles))
				continue;
			bool ran = cycles > thread.cycles + kSampleCycles;
			if ((ran || thread.id == gameThread) && taken < kMaxSamples) {
				Take(thread, ran);
				QueryThreadCycleTime(thread.handle, &cycles);
			}
			thread.cycles = cycles;
		}
		Sleep(1);
	}
	timeEndPeriod(1);
}

json Modules() {
	json modules = json::array();
	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
	if (snapshot == INVALID_HANDLE_VALUE)
		return modules;
	MODULEENTRY32 entry = {sizeof(entry)};
	for (BOOL more = Module32First(snapshot, &entry); more; more = Module32Next(snapshot, &entry)) {
		modules.push_back({{"name", entry.szModule}, {"path", entry.szExePath},
			{"base", (unsigned int)entry.modBaseAddr}, {"size", entry.modBaseSize}});
	}
	CloseHandle(snapshot);
	return modules;
}

bool WriteAll(FILE* file, const void* bytes, size_t count) {
	return fwrite(bytes, 1, count, file) == count;
}

}  // namespace

std::string Start(const std::string& path) {
	if (sampler.joinable())
		return "a sampling is under way already";
	samples = (Sample*)VirtualAlloc(NULL, kMaxSamples * sizeof(Sample), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	if (!samples)
		return "no memory for the samples";
	folder = path;
	taken = 0;
	sampling = true;
	sampler = std::thread(Run);
	return "";
}

std::string Stop() {
	if (!sampler.joinable())
		return "";
	sampling = false;
	sampler.join();
	for (Watched& thread : watched)
		CloseHandle(thread.handle);
	watched.clear();
	code.clear();

	std::string error;
	FILE* file = nullptr;
	if (fopen_s(&file, (folder + "\\samples.bin").c_str(), "wb") == 0 && file) {
		DWORD sizes[2] = {sizeof(Sample), kStackWords};
		bool written = WriteAll(file, "BHSAMPL1", 8) && WriteAll(file, sizes, sizeof(sizes))
			&& WriteAll(file, samples, taken * sizeof(Sample));
		if (fclose(file) != 0 || !written)
			error = "cannot write samples.bin to " + folder;
	} else {
		error = "cannot write samples.bin to " + folder;
	}
	VirtualFree(samples, 0, MEM_RELEASE);
	samples = nullptr;

	std::string modules = Modules().dump(1);
	if (fopen_s(&file, (folder + "\\modules.json").c_str(), "wb") == 0 && file) {
		bool written = WriteAll(file, modules.data(), modules.size());
		if ((fclose(file) != 0 || !written) && error.empty())
			error = "cannot write modules.json to " + folder;
	} else if (error.empty()) {
		error = "cannot write modules.json to " + folder;
	}
	return error;
}

void NoteGameThread(DWORD thread) {
	gameThread = thread;
}

}  // namespace Sampler
}  // namespace Agent

#endif
