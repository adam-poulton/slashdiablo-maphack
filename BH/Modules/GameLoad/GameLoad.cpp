#include "GameLoad.h"
#include <atomic>
#include <mutex>
#include <set>
#include "GameFiles.h"
#include "NameHash.h"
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

// Storm 1.13c: how it hashes a file's name, the three calls to that in its search
// of one archive for a file, and where it holds the address of the table the
// hash is made with. An archive the file is not in is searched too, so a file is
// hashed three times over for every archive that comes before its own.
#define HASH_NAME				0x25ED0
#define HASH_FOR_PLACE			0x26ACC
#define HASH_FOR_FIRST_CHECK	0x26AD7
#define HASH_FOR_SECOND_CHECK	0x26AE4
#define HASH_TABLE				0x53120

// Read where the game's code is stood in for, which is on whichever thread the
// game looks a string up, or opens or reads a file, from.
static bool fasterLoading = true;

// Whether the game's reads come here, set once and before there is any game.
static bool readsHere = false;

// Set once the tables that say what an area's monsters are drawn from are read.
static std::atomic<bool> tablesRead(false);

// The areas read ahead for in this game, and the room the player was last seen
// in. The game loop's alone, which is told of a game's end by leftGame.
static std::set<DWORD> areasAhead;
static const Room2* lastRoom = NULL;
static std::atomic<bool> leftGame(false);

// Storm's hash of a name and the table it is made with, found before the calls to
// it come here.
static DWORD stormHash = 0;
static const uint32_t* const* hashTable = NULL;

static StringIndex::Cache indexes;
static std::mutex indexesLock;

static WORD __stdcall FindString_Interception(void* table, const wchar_t** strings,
		const char* key, const wchar_t** text) {
	if (!fasterLoading)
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

// Storm's own hash puts every letter in upper case through the C runtime, which
// looks up the thread's locale for each of them.
static DWORD __stdcall HashName_Interception(const char* name, DWORD kind) {
	if (fasterLoading && name)
		return NameHash::Of(*hashTable, name, kind);

	DWORD hash;
	__asm {
		push kind
		mov eax, name
		call stormHash
		mov hash, eax
	}
	return hash;
}

// Storm passes the name in eax and the kind on the stack, which the hash clears.
static void __declspec(naked) HashName_ASM() {
	__asm {
		push dword ptr [esp + 4]
		push eax
		call HashName_Interception
		ret 4
	}
}

static BOOL __stdcall Read_Interception(HANDLE file, void* buffer, DWORD count, DWORD* read,
		void* overlapped, DWORD priority, DWORD unused) {
	// A read that is answered later is Storm's alone.
	if (!fasterLoading || overlapped || !file || !buffer || !GameFiles::Read(file, buffer, count))
		return STORM_ReadFile(file, buffer, count, read, overlapped, priority, unused);
	if (read)
		*read = count;
	return TRUE;
}

// Lets go of what is kept once nothing is to be.
static void ApplySetting() {
	if (!fasterLoading)
		GameFiles::Forget();
}

static Patch* findStringPatches[] = {
	new Patch(Call, D2LANG, { FIND_IN_PATCH_TABLE, 0 }, (int)FindString_Interception, 5),
	new Patch(Call, D2LANG, { FIND_IN_EXPANSION_TABLE, 0 }, (int)FindString_Interception, 5),
	new Patch(Call, D2LANG, { FIND_IN_GAME_TABLE, 0 }, (int)FindString_Interception, 5),
};

static Patch* hashNamePatches[] = {
	new Patch(Call, STORM, { HASH_FOR_PLACE, 0 }, (int)HashName_ASM, 5),
	new Patch(Call, STORM, { HASH_FOR_FIRST_CHECK, 0 }, (int)HashName_ASM, 5),
	new Patch(Call, STORM, { HASH_FOR_SECOND_CHECK, 0 }, (int)HashName_ASM, 5),
};

static Patch* readPatch = new Patch(Bytes, FOG, { FOG_STORM_READ, 0 }, (int)Read_Interception, 4);

// Whether a call to one of the game's functions is still what stands at an
// offset of its DLL, which it is not where something else has got there first.
static bool Calls(Dll dll, int offset, int function) {
	const BYTE* call = (const BYTE*)Patch::GetDllOffset(dll, offset);
	if (call[0] != 0xE8)
		return false;
	int target = (int)call + 5 + *(const int*)(call + 1);
	return target == Patch::GetDllOffset(dll, function);
}

// Whether Fog still reads through Storm itself.
static bool ReadsThroughStorm() {
	return *(const int*)Patch::GetDllOffset(FOG, FOG_STORM_READ) == Patch::GetDllOffset(STORM, STORM_READ);
}

void GameLoad::OnLoad() {
	LoadConfig();
	Settings::AddBool(GetName(), Settings::Section::PerformanceLoading, "Faster Loading",
		"Faster loading", &fasterLoading,
		"Makes games and areas load faster. Only turn it off if the game crashes while loading.");

	// In once and for the session, with the switch read where each patch runs:
	// a string is looked up and a file opened or read wherever the game wants one,
	// so there is no moment at which this code is known to be idle.
	if (D2Version::GetGameVersionID() != VERSION_113c)
		return;
	if (Calls(D2LANG, FIND_IN_PATCH_TABLE, FIND_STRING)
			&& Calls(D2LANG, FIND_IN_EXPANSION_TABLE, FIND_STRING)
			&& Calls(D2LANG, FIND_IN_GAME_TABLE, FIND_STRING)) {
		for (Patch* patch : findStringPatches)
			patch->Install();
	}
	if (Calls(STORM, HASH_FOR_PLACE, HASH_NAME) && Calls(STORM, HASH_FOR_FIRST_CHECK, HASH_NAME)
			&& Calls(STORM, HASH_FOR_SECOND_CHECK, HASH_NAME)) {
		stormHash = Patch::GetDllOffset(STORM, HASH_NAME);
		hashTable = (const uint32_t* const*)Patch::GetDllOffset(STORM, HASH_TABLE);
		for (Patch* patch : hashNamePatches)
			patch->Install();
	}
	if (ReadsThroughStorm())
		readsHere = readPatch->Install();
}

void GameLoad::LoadConfig() {
	fasterLoading = true;
	BH::config->ReadBoolean("Faster Loading", fasterLoading);
	ApplySetting();
}

void GameLoad::OnSettingsChanged(const vector<string>& keys) {
	ApplySetting();
}

void GameLoad::MpqLoaded() {
	tablesRead = true;
}

// What an area's monsters are drawn from is read ahead as soon as a room of it
// is next to the player's, which is before any of them can be seen.
void GameLoad::OnLoop() {
	if (leftGame.exchange(false)) {
		areasAhead.clear();
		lastRoom = NULL;
	}
	UnitAny* player = D2CLIENT_GetPlayerUnit();
	if (!fasterLoading || !readsHere || !tablesRead || !player || !player->pPath || !player->pPath->pRoom1)
		return;
	Room2* room = player->pPath->pRoom1->pRoom2;
	if (!room || room == lastRoom)
		return;
	lastRoom = room;

	const bool normal = D2CLIENT_GetDifficulty() == 0;
	const auto readAhead = [normal](const Room2* nearby) {
		if (nearby && nearby->pLevel && areasAhead.insert(nearby->pLevel->dwLevelNo).second)
			GameFiles::ReadAheadFor(nearby->pLevel->dwLevelNo, normal);
	};
	readAhead(room);
	for (DWORD i = 0; room->pRoom2Near && i < room->dwRoomsNear; i++)
		readAhead(room->pRoom2Near[i]);
}

void GameLoad::OnGameExit() {
	GameFiles::StopReadingAhead();
	leftGame = true;
}

void GameLoad::OnUnload() {
	for (Patch* patch : findStringPatches)
		patch->Remove();
	for (Patch* patch : hashNamePatches)
		patch->Remove();
	readPatch->Remove();
}
