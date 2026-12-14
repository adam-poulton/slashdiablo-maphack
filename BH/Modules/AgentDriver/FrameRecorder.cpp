#ifdef BH_AGENT

#include "FrameRecorder.h"

#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <thread>

#include "nlohmann/json.hpp"

using nlohmann::json;

namespace Agent {
namespace FrameRecorder {

namespace {

constexpr int kBytesPerPixel = 4;
// A pixel whose every channel is at or under this is black. The game's black is
// 0, and a renderer that scales the canvas leaves it a step or two above that.
constexpr int kDarkLevel = 8;
// Frames presented and not yet written, past which a frame is noted without its
// pixels: a writer that falls behind then holds this many frames and no more.
constexpr size_t kMaxWaiting = 32;
constexpr const char* kManifest = "recording.json";

struct Frame {
	double ms;
	// How long reading the frame back held up the presenting thread.
	double read;
	int width;
	int height;
	// Empty for a frame noted without its pixels.
	std::vector<unsigned char> pixels;
};

std::mutex lock;
std::condition_variable woken;
std::atomic<bool> recording(false);
LARGE_INTEGER started;
LARGE_INTEGER frequency;

// Under lock.
bool stopping = false;
bool limited = false;
std::deque<Frame> waiting;
size_t waitingWithPixels = 0;
int presented = 0;
int limit = 0;
json events;

// The writer's, and Stop's once the writer has ended.
std::thread writer;
std::string folder;
json frames;

double Rounded(double value, double scale) {
	return std::round(value * scale) / scale;
}

// The frame's mean colour, its share of black pixels and, when the frame before
// it has the same size, the mean difference from it in each channel, 0 to 255.
void Measure(const Frame& frame, const std::vector<unsigned char>& before, json& entry) {
	size_t count = (size_t)frame.width * frame.height;
	const unsigned char* pixel = frame.pixels.data();
	const unsigned char* previous = before.size() == frame.pixels.size() ? before.data() : nullptr;
	unsigned long long sum[3] = {}, dark = 0, change = 0;
	for (size_t i = 0; i < count; i++, pixel += kBytesPerPixel) {
		for (int c = 0; c < 3; c++)
			sum[c] += pixel[c];
		if (pixel[0] <= kDarkLevel && pixel[1] <= kDarkLevel && pixel[2] <= kDarkLevel)
			dark++;
		if (previous) {
			for (int c = 0; c < 3; c++)
				change += (unsigned long long)std::abs((int)pixel[c] - (int)previous[c]);
			previous += kBytesPerPixel;
		}
	}
	entry["mean"] = {Rounded((double)sum[2] / count, 10), Rounded((double)sum[1] / count, 10),
		Rounded((double)sum[0] / count, 10)};
	entry["dark"] = Rounded((double)dark / count, 10000);
	if (before.size() == frame.pixels.size())
		entry["change"] = Rounded((double)change / (count * 3), 100);
}

bool WriteFile(const std::string& path, const std::vector<unsigned char>& pixels) {
	FILE* file = nullptr;
	if (fopen_s(&file, path.c_str(), "wb") != 0 || !file)
		return false;
	bool written = fwrite(pixels.data(), 1, pixels.size(), file) == pixels.size();
	return fclose(file) == 0 && written;
}

void Write() {
	std::vector<unsigned char> before;
	while (true) {
		Frame frame;
		{
			std::unique_lock<std::mutex> guard(lock);
			woken.wait(guard, [] { return !waiting.empty() || stopping; });
			if (waiting.empty())
				return;
			frame = std::move(waiting.front());
			waiting.pop_front();
			if (!frame.pixels.empty())
				waitingWithPixels--;
		}
		json entry = {{"ms", Rounded(frame.ms, 100)}, {"read", Rounded(frame.read, 100)},
			{"size", {frame.width, frame.height}}};
		if (frame.pixels.empty()) {
			entry["dropped"] = true;
			before.clear();
		} else {
			Measure(frame, before, entry);
			char name[32];
			sprintf_s(name, "%05d.bgra", (int)frames.size());
			if (WriteFile(folder + "\\" + name, frame.pixels))
				entry["file"] = name;
			else
				entry["dropped"] = true;
			before = std::move(frame.pixels);
		}
		frames.push_back(std::move(entry));
	}
}

}  // namespace

std::string Start(const std::string& path, int frameLimit) {
	if (writer.joinable())
		return "a recording is under way already";
	if (frameLimit <= 0)
		return "a recording's \"limit\" is a number of frames";
	if (!CreateDirectoryA(path.c_str(), NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
		return "cannot make the folder " + path;
	folder = path;
	frames = json::array();
	{
		std::lock_guard<std::mutex> guard(lock);
		stopping = false;
		limited = false;
		waiting.clear();
		waitingWithPixels = 0;
		presented = 0;
		limit = frameLimit;
		events = json::array();
		QueryPerformanceFrequency(&frequency);
		QueryPerformanceCounter(&started);
	}
	writer = std::thread(Write);
	recording = true;
	return "";
}

std::string Stop(int& count, int& dropped) {
	if (!writer.joinable())
		return "nothing is being recorded";
	bool wasLimited;
	json noted;
	{
		std::lock_guard<std::mutex> guard(lock);
		recording = false;
		stopping = true;
		wasLimited = limited;
		noted = std::move(events);
	}
	woken.notify_all();
	writer.join();

	count = (int)frames.size();
	dropped = 0;
	for (const json& frame : frames)
		dropped += frame.value("dropped", false) ? 1 : 0;
	json manifest = {{"frames", std::move(frames)}, {"events", std::move(noted)}, {"limited", wasLimited},
		{"ms", Rounded(Now(), 100)}};
	frames = json::array();
	std::string text = manifest.dump(1);
	std::vector<unsigned char> bytes(text.begin(), text.end());
	if (!WriteFile(folder + "\\" + kManifest, bytes))
		return std::string("cannot write ") + kManifest + " to " + folder;
	return "";
}

bool Recording() {
	return recording;
}

double Now() {
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return (double)(now.QuadPart - started.QuadPart) * 1000.0 / (double)frequency.QuadPart;
}

void Presented(double ms, int width, int height, std::vector<unsigned char>&& pixels) {
	double read = Now() - ms;
	{
		std::lock_guard<std::mutex> guard(lock);
		if (!recording)
			return;
		Frame frame = {ms, read, width, height, {}};
		if (waitingWithPixels < kMaxWaiting && pixels.size() == (size_t)width * height * kBytesPerPixel) {
			frame.pixels = std::move(pixels);
			waitingWithPixels++;
		}
		waiting.push_back(std::move(frame));
		if (++presented >= limit) {
			recording = false;
			limited = true;
		}
	}
	woken.notify_one();
}

void Observe(UINT message, WPARAM wParam) {
	const char* input = nullptr;
	switch (message) {
	case WM_LBUTTONDOWN: input = "left down"; break;
	case WM_LBUTTONUP: input = "left up"; break;
	case WM_RBUTTONDOWN: input = "right down"; break;
	case WM_RBUTTONUP: input = "right up"; break;
	case WM_KEYDOWN: case WM_SYSKEYDOWN: input = "key down"; break;
	case WM_KEYUP: case WM_SYSKEYUP: input = "key up"; break;
	}
	if (!input || !recording)
		return;
	json event = {{"ms", Rounded(Now(), 100)}, {"input", input}};
	if (message != WM_LBUTTONDOWN && message != WM_LBUTTONUP && message != WM_RBUTTONDOWN && message != WM_RBUTTONUP)
		event["key"] = (unsigned int)wParam;
	std::lock_guard<std::mutex> guard(lock);
	events.push_back(std::move(event));
}

}  // namespace FrameRecorder
}  // namespace Agent

#endif
