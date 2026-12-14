#include "GameLoad.h"
#include <algorithm>
#include <iterator>
#include <mutex>
#include <new>
#include "ReadCache.h"
#include "StringIndex.h"
#include "../Settings/SettingsRegistry.h"
#include "../../BH.h"
#include "../../D2Ptrs.h"
#include "../../Patch.h"

// D2Lang 1.13c: the search of one string table for a key, and the three calls
// to it, all in the lookup of a string by its key (ordinal 10010): the patch's
// table, the expansion's and the original game's, in that order.
#define FIND_STRING				0x9360
#define FIND_IN_PATCH_TABLE		0xA835
#define FIND_IN_EXPANSION_TABLE	0xA85D
#define FIND_IN_GAME_TABLE		0xA881

// Fog 1.13c: where it holds the address of Storm's read (ordinal 289), which
// every read the game makes of a file goes through.
#define FOG_STORM_READ			0x251E8
#define STORM_READ				-289

// What the reads kept may come to, in megabytes. A game started in a town
// reads about thirty before it settles, and a visit to every waypoint of the
// five acts brings it to about eighty.
static const char* const ReadsHeldKey = "Game Files Kept";
static const unsigned int ReadsHeldChoices[] = { 64, 96 };

// Both switches are read where the game's code is stood in for, which is on
// whichever thread the game looks a string up or reads a file from.
static bool indexStrings = true;
static bool keepReads = true;
static unsigned int readsHeld = ReadsHeldChoices[0];

static StringIndex::Cache indexes;
static std::mutex indexesLock;

static ReadCache::Store reads(ReadsHeldChoices[0] * 1024 * 1024);
static std::mutex readsLock;

// A file as Storm 1.13c holds one open, as far as where its next read starts.
// Storm's own way of asking where that is moves it: one short of the end of
// the file if it was at the end, which is where a read of a whole file leaves
// it.
struct StormFile {
	BYTE unknown[0x11C];
	DWORD position;
};

static WORD __stdcall FindString_Interception(void* table, const wchar_t** strings,
		const char* key, const wchar_t** text) {
	if (!indexStrings)
		return D2LANG_FindStringByKey(table, strings, key, text);

	const StringIndex::Header* head = (const StringIndex::Header*)table;
	int slot;
	{
		std::lock_guard<std::mutex> guard(indexesLock);
		slot = indexes.Find(head, key);
	}
	if (slot == StringIndex::NotFound)
		return 0xFFFF;
	// The game stops with an error at a string it holds no text for, which is
	// left to it.
	if (!strings[slot])
		return D2LANG_FindStringByKey(table, strings, key, text);
	*text = strings[slot];
	return StringIndex::SlotAt(head, slot)->string;
}

// What tells a read of a file from every other, where the file is one that
// cannot change under the game: one inside an archive. A file read straight
// from the disk, as the game does when it is started with -direct, is one
// whoever is working on it expects to see read again.
static bool ReadOf(HANDLE file, DWORD count, ReadCache::Key& key) {
	HANDLE archive = NULL;
	if (!STORM_GetFileArchive(file, &archive) || !archive)
		return false;
	char name[MAX_PATH];
	if (!STORM_GetArchiveName(archive, name, sizeof(name)) || !name[0])
		return false;
	key.archive = name;
	if (!STORM_GetFileName(file, name, sizeof(name)) || !name[0])
		return false;
	key.file = name;
	key.size = STORM_GetFileSize(file, NULL);
	key.offset = ((const StormFile*)file)->position;
	key.count = count;
	return true;
}

// Leaves a file where a read of so much from an offset leaves it. Storm moves
// it there, letting go of what it had read ahead, but stops one short of the
// end of the file.
static void LeaveAfterRead(HANDLE file, DWORD offset, DWORD length) {
	STORM_SetFilePointer(file, (LONG)(offset + length), NULL, FILE_BEGIN);
	((StormFile*)file)->position = offset + length;
}

static BOOL __stdcall Read_Interception(HANDLE file, void* buffer, DWORD count, DWORD* read,
		void* overlapped, DWORD priority, DWORD unused) {
	// A read that is answered later is Storm's alone.
	ReadCache::Key key;
	if (!keepReads || overlapped || !buffer || !count || !ReadOf(file, count, key))
		return STORM_ReadFile(file, buffer, count, read, overlapped, priority, unused);

	bool kept = false;
	DWORD length = 0;
	{
		std::lock_guard<std::mutex> guard(readsLock);
		const std::string* bytes = reads.Find(key);
		if (bytes) {
			kept = true;
			length = bytes->length();
			memcpy(buffer, bytes->data(), length);
		}
	}
	if (kept) {
		LeaveAfterRead(file, key.offset, length);
		if (read)
			*read = length;
		return TRUE;
	}

	// Storm calls a read done only when it gave all that was asked for.
	BOOL done = STORM_ReadFile(file, buffer, count, read, overlapped, priority, unused);
	if (done) {
		std::lock_guard<std::mutex> guard(readsLock);
		try {
			reads.Keep(key, buffer, count);
		} catch (const std::bad_alloc&) {
			reads.Clear();
		}
	}
	return done;
}

// Brings what is kept into line with the settings.
static void HoldReads() {
	std::lock_guard<std::mutex> guard(readsLock);
	reads.Resize((size_t)readsHeld * 1024 * 1024);
	if (!keepReads)
		reads.Clear();
}

static Patch* findStringPatches[] = {
	new Patch(Call, D2LANG, { FIND_IN_PATCH_TABLE, 0 }, (int)FindString_Interception, 5),
	new Patch(Call, D2LANG, { FIND_IN_EXPANSION_TABLE, 0 }, (int)FindString_Interception, 5),
	new Patch(Call, D2LANG, { FIND_IN_GAME_TABLE, 0 }, (int)FindString_Interception, 5),
};

static Patch* readPatch = new Patch(Bytes, FOG, { FOG_STORM_READ, 0 }, (int)Read_Interception, 4);

// Whether a call to the game's search is still what stands at an offset of
// D2Lang's, which it is not where something else has got there first.
static bool CallsFindString(int offset) {
	const BYTE* call = (const BYTE*)Patch::GetDllOffset(D2LANG, offset);
	if (call[0] != 0xE8)
		return false;
	int target = (int)call + 5 + *(const int*)(call + 1);
	return target == Patch::GetDllOffset(D2LANG, FIND_STRING);
}

// Whether Fog still reads through Storm itself.
static bool ReadsThroughStorm() {
	return *(const int*)Patch::GetDllOffset(FOG, FOG_STORM_READ) == Patch::GetDllOffset(STORM, STORM_READ);
}

void GameLoad::OnLoad() {
	LoadConfig();
	Settings::AddBool(GetName(), Settings::Section::LobbyJoining, "Keep Game Files In Memory",
		"Keep game files in memory", &keepReads,
		"Keeps what the game reads from its archives, so that the next game, act or "
		"area to ask for it gets it without the archive being read and unpacked "
		"again. Off leaves every read to the game.");
	Settings::AddChoice(GetName(), Settings::Section::LobbyJoining, ReadsHeldKey,
		"Memory for game files", &readsHeld, { "64 MB", "96 MB" },
		std::vector<unsigned int>(std::begin(ReadsHeldChoices), std::end(ReadsHeldChoices)),
		"The most that is kept. Past it, what was used longest ago is let go. 64 MB "
		"is more than a session in one or two acts uses. A session that goes through "
		"all five uses more than 64 MB.",
		"Keep Game Files In Memory");
	Settings::AddBool(GetName(), Settings::Section::LobbyJoining, "Index Game Text",
		"Faster text lookups", &indexStrings,
		"Finds the game's text through an index rather than by the search the game "
		"makes, which it repeats thousands of times as every game loads. Off leaves "
		"each lookup to the game.");

	// In once and for the session, with each switch read where its patch runs:
	// a string is looked up and a file read from wherever the game wants one,
	// so there is no moment at which this code is known to be idle.
	if (D2Version::GetGameVersionID() != VERSION_113c)
		return;
	if (CallsFindString(FIND_IN_PATCH_TABLE) && CallsFindString(FIND_IN_EXPANSION_TABLE)
			&& CallsFindString(FIND_IN_GAME_TABLE)) {
		for (Patch* patch : findStringPatches)
			patch->Install();
	}
	if (ReadsThroughStorm())
		readPatch->Install();
}

void GameLoad::LoadConfig() {
	indexStrings = true;
	keepReads = true;
	BH::config->ReadBoolean("Index Game Text", indexStrings);
	BH::config->ReadBoolean("Keep Game Files In Memory", keepReads);
	BH::config->ReadInt(ReadsHeldKey, readsHeld, ReadsHeldChoices[0]);
	if (std::find(std::begin(ReadsHeldChoices), std::end(ReadsHeldChoices), readsHeld) == std::end(ReadsHeldChoices))
		readsHeld = ReadsHeldChoices[0];
	HoldReads();
}

void GameLoad::OnSettingsChanged(const vector<string>& keys) {
	HoldReads();
}

void GameLoad::OnUnload() {
	for (Patch* patch : findStringPatches)
		patch->Remove();
	readPatch->Remove();
}
