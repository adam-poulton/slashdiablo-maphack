#include "GameFiles.h"
#include <algorithm>
#include <cstddef>
#include <deque>
#include <memory>
#include <mutex>
#include <new>
#include <set>
#include <string>
#include <vector>
#include "AreaArt.h"
#include "PackedFile.h"
#include "ReadCache.h"
#include "../../D2Ptrs.h"
#include "../../Task.h"

namespace GameFiles {

namespace {

// The most that is kept, in bytes. A game started in a town reads about thirty
// megabytes before it settles, a visit to every waypoint of the five acts
// brings it to about eighty, and one in each difficulty to about ninety. It has
// to be more than a player goes round: with less, each area's files are let go
// of just before the player is back for them.
const size_t Kept = 128 * 1024 * 1024;

// How many blocks are read ahead at a time, so that the first of a large file
// are there to be used before the last are read.
const uint32_t BlocksAhead = 64;

// How much of a .dt1 comes before what says where its tiles are. The game reads
// that much, and what says where the tiles are, of every file an area could be
// drawn from; it reads on only in those the area is drawn from.
const DWORD TileFileHeader = 276;

// Where Storm 1.13c keeps a file in an archive.
struct StormEntry {
	DWORD position;			// in the archive
	DWORD packed;
	DWORD size;
	DWORD flags;
};

// An archive as Storm 1.13c holds one open.
struct StormArchive {
	BYTE _1[8];
	char name[MAX_PATH];	// the path it was opened by
	BYTE _2[0x14];
	DWORD block;			// size of the blocks its files are cut into
};

// A file as Storm 1.13c holds one open.
struct StormFile {
	BYTE _1[8];
	char name[MAX_PATH];
	HANDLE disk;			// INVALID_HANDLE_VALUE for a file in an archive
	StormArchive* archive;
	const StormEntry* entry;
	DWORD key;
	DWORD position;			// where its next read starts
};

static_assert(offsetof(StormArchive, block) == 0x120, "Storm's archive");
static_assert(offsetof(StormFile, disk) == 0x10C, "Storm's file");
static_assert(offsetof(StormFile, position) == 0x11C, "Storm's file");

// An archive as it is read here. The game and what is read ahead of it each have
// a handle, since reads through one handle wait for each other.
struct Archive {
	std::string name;
	HANDLE forGame;
	HANDLE ahead;
};

// A file as it is read here.
struct Opened {
	const Archive* archive;
	ReadCache::File file;
	PackedFile::Entry entry;
};

// Never freed, nor any handle closed: BH unloads from DllMain, with the thread
// that reads ahead stopped wherever it was.
std::vector<Archive*>& archives = *new std::vector<Archive*>;
std::mutex archivesLock;

ReadCache::Store& store = *new ReadCache::Store(Kept);
std::mutex storeLock;

// What is to be read ahead, the first of these before the next: files the game
// has begun to read, monsters, and areas whose monsters are to be looked up.
struct Area {
	unsigned int id;
	bool normal;
};
std::deque<Opened>& files = *new std::deque<Opened>;
std::deque<unsigned int>& monsters = *new std::deque<unsigned int>;
std::deque<Area>& areas = *new std::deque<Area>;
// Which monsters, and which of their pictures, there is no more to be read of.
std::set<unsigned int>& monstersRead = *new std::set<unsigned int>;
std::set<std::string>& picturesRead = *new std::set<std::string>;
bool readingAhead = false;
std::mutex aheadLock;

HANDLE OpenArchive(const char* name) {
	return CreateFileA(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
		NULL, OPEN_EXISTING, 0, NULL);
}

// An archive by its path, with the number it is kept under.
const Archive* ArchiveNamed(const char* name, uint32_t& number) {
	std::lock_guard<std::mutex> guard(archivesLock);
	for (number = 0; number < archives.size(); number++)
		if (archives[number]->name == name)
			return archives[number];
	std::unique_ptr<Archive> archive(new Archive);
	archive->name = name;
	archive->forGame = OpenArchive(name);
	archive->ahead = OpenArchive(name);
	archives.push_back(archive.get());
	return archive.release();
}

// What there is to know of a file Storm has open. False for one that is not
// read here.
bool Describe(const StormFile* file, Opened& opened) {
	if (file->disk != INVALID_HANDLE_VALUE || !file->archive || !file->entry)
		return false;
	const StormEntry& entry = *file->entry;
	opened.entry = { entry.position, entry.packed, entry.size, entry.flags, file->archive->block };
	if (!PackedFile::CanRead(opened.entry))
		return false;
	opened.archive = ArchiveNamed(file->archive->name, opened.file.archive);
	opened.file.position = entry.position;
	opened.file.size = entry.size;
	opened.file.block = file->archive->block;
	return opened.archive->forGame != INVALID_HANDLE_VALUE
		&& opened.archive->ahead != INVALID_HANDLE_VALUE;
}

bool ReadBlocks(const Opened& opened, HANDLE archive, uint32_t first, uint32_t count,
		std::vector<uint8_t>& bytes) {
	return PackedFile::ReadBlocks(opened.entry, [archive](uint32_t position, void* out, uint32_t length) {
		OVERLAPPED from = {};
		from.Offset = position;
		DWORD read = 0;
		return ReadFile(archive, out, length, &read, &from) && read == length;
	}, first, count, bytes);
}

void Keep(const Opened& opened, uint32_t first, const std::vector<uint8_t>& bytes) {
	std::lock_guard<std::mutex> guard(storeLock);
	try {
		store.Keep(opened.file, first, bytes);
	} catch (const std::bad_alloc&) {
		store.Clear();
	}
}

// Leaves a file where a read up to an offset leaves it. Storm moves it there,
// letting go of what it had read ahead, but stops one short of the end of the
// file.
void LeaveAt(StormFile* file, DWORD offset) {
	STORM_SetFilePointer((HANDLE)file, (LONG)offset, NULL, FILE_BEGIN);
	file->position = offset;
}

bool IsTileFile(const StormFile* file) {
	const size_t length = strnlen(file->name, sizeof(file->name));
	return length > 4 && _strnicmp(file->name + length - 4, ".dt1", 4) == 0;
}

// Reads and keeps so many of a file's first blocks, as far as they are not held.
void ReadFront(const Opened& opened, uint32_t blocks) {
	std::vector<uint8_t> bytes;
	for (uint32_t first = 0; first < blocks; first += BlocksAhead) {
		const uint32_t count = (std::min)(BlocksAhead, blocks - first);
		uint32_t held = 0;
		{
			std::lock_guard<std::mutex> guard(storeLock);
			while (held < count && store.Holds(opened.file, first + held))
				held++;
		}
		if (held == count)
			continue;
		if (!ReadBlocks(opened, opened.archive->ahead, first, count, bytes))
			return;
		Keep(opened, first, bytes);
	}
}

bool Find(const std::string& path, Opened& opened) {
	HANDLE file = NULL;
	if (!STORM_OpenFile(path.c_str(), &file) || !file)
		return false;
	const bool known = Describe((const StormFile*)file, opened);
	STORM_CloseFile(file);
	return known;
}

bool ReadWhole(const std::string& path, std::vector<uint8_t>& bytes) {
	Opened opened;
	if (!Find(path, opened) ||
			!ReadBlocks(opened, opened.archive->ahead, 0, PackedFile::Blocks(opened.entry), bytes))
		return false;
	Keep(opened, 0, bytes);
	return true;
}

void ReadMonster(unsigned int monster) {
	for (const std::string& path : AreaArt::PicturesOf(monster, ReadWhole)) {
		{
			std::lock_guard<std::mutex> guard(aheadLock);
			if (!picturesRead.insert(path).second)
				continue;
		}
		Opened opened;
		if (Find(path, opened))
			ReadFront(opened, 1);
	}
}

// Reads one thing ahead. False once there is nothing left to be.
bool ReadNext() {
	Opened file;
	unsigned int monster = 0;
	{
		std::lock_guard<std::mutex> guard(aheadLock);
		if (files.empty() && monsters.empty() && !areas.empty()) {
			const Area area = areas.front();
			areas.pop_front();
			for (unsigned int listed : AreaArt::InArea(area.id, area.normal))
				if (monstersRead.insert(listed).second)
					monsters.push_back(listed);
			for (unsigned int placed : AreaArt::PlacedInActOf(area.id))
				if (monstersRead.insert(placed).second)
					monsters.push_back(placed);
			return true;
		}
		if (files.empty() && monsters.empty()) {
			readingAhead = false;
			return false;
		}
		if (files.empty()) {
			monster = monsters.front();
			monsters.pop_front();
			file.archive = NULL;
		} else {
			file = files.front();
			files.pop_front();
		}
	}
	if (file.archive)
		ReadFront(file, PackedFile::Blocks(file.entry));
	else
		ReadMonster(monster);
	return true;
}

// Sets off the reading ahead of what has just been put down to be, unless it is
// under way. Called with aheadLock held.
void SetOff() {
	if (readingAhead)
		return;
	readingAhead = true;
	Task::Enqueue([]() -> void {
		try {
			while (ReadNext()) {}
		} catch (const std::bad_alloc&) {
			StopReadingAhead();
			std::lock_guard<std::mutex> guard(aheadLock);
			readingAhead = false;
		}
	});
}

void ReadRestAhead(const Opened& opened) {
	std::lock_guard<std::mutex> guard(aheadLock);
	for (const Opened& waiting : files)
		if (waiting.file.archive == opened.file.archive && waiting.file.position == opened.file.position)
			return;
	files.push_back(opened);
	SetOff();
}

}  // namespace

bool Read(HANDLE handle, void* buffer, DWORD count) {
	StormFile* file = (StormFile*)handle;
	const DWORD offset = file->position;
	try {
		Opened opened;
		if (!count || !Describe(file, opened) || offset > opened.file.size
				|| count > opened.file.size - offset)
			return false;

		bool held;
		{
			std::lock_guard<std::mutex> guard(storeLock);
			held = store.Read(opened.file, offset, count, buffer);
		}
		if (!held) {
			const uint32_t block = opened.file.block;
			const uint32_t first = offset / block;
			std::vector<uint8_t> bytes;
			if (!ReadBlocks(opened, opened.archive->forGame, first, (offset + count - 1) / block - first + 1,
					bytes))
				return false;
			memcpy(buffer, bytes.data() + (offset - first * block), count);
			Keep(opened, first, bytes);
			if (offset > TileFileHeader && IsTileFile(file))
				ReadRestAhead(opened);
		}
	} catch (const std::bad_alloc&) {
		return false;
	}
	LeaveAt(file, offset + count);
	return true;
}

void ReadAheadFor(unsigned int area, bool normal) {
	std::lock_guard<std::mutex> guard(aheadLock);
	areas.push_back({ area, normal });
	SetOff();
}

void StopReadingAhead() {
	std::lock_guard<std::mutex> guard(aheadLock);
	files.clear();
	monsters.clear();
	areas.clear();
	monstersRead.clear();
	picturesRead.clear();
}

void Forget() {
	StopReadingAhead();
	std::lock_guard<std::mutex> guard(storeLock);
	store.Clear();
}

}
