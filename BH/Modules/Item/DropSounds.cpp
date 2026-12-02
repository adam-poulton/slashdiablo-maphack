#include "DropSounds.h"
#include <algorithm>
#include <cstring>

namespace DropSounds {
	namespace {
		// Rows of data\global\excel\sounds.txt as Patch_D2.mpq has it in 1.13c.
		const Named Names[] = {
			{ 242, "Rune" },
			{ 217, "Gem" },
			{ 226, "Jewel" },
			{ 241, "Ring" },
			{ 205, "Amulet" },
			{ 214, "Charm" },
			{ 240, "Rare item" },
			{ 221, "Gold" },
			{ 243, "Scroll" },
			{ 207, "Book" },
			{ 227, "Key" },
			{ 237, "Potion" },
			{ 232, "Skull" },
			{ 216, "Item flipping" },
			{ 7, "Level up" },
			{ 14, "Quest done" },
			{ 13, "Identify" },
			{ 5, "Stat point" },
			{ 16, "Hostility" },
			{ 9, "Item breaking" },
			{ 2547, "Large chest" },
			{ 2548, "Special chest" },
		};

		char Lowered(char c) {
			return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
		}

		std::string Lower(std::string text) {
			for (char& c : text)
				c = Lowered(c);
			return text;
		}

		bool EndsWith(const std::string& lowered, const char* end) {
			size_t length = strlen(end);
			return lowered.size() > length &&
				lowered.compare(lowered.size() - length, length, end) == 0;
		}

		std::string FilePrefix() {
			return std::string(FileFolder) + "/";
		}

		/*
		 * Every file BH has heard of while it runs, whether from the folder or
		 * from a filter naming it, in the order it first heard of each: a
		 * file's number is its place here. Names are matched whatever their
		 * case, as Windows matches them, and kept as first spelled.
		 */
		struct File {
			std::string name;
			bool inFolder;
		};

		struct Files {
			std::mutex guard;
			std::vector<File> heard;
			unsigned int revision;

			Files() : revision(0) {}

			// Holding the guard. The number of a name, given one if it has none.
			unsigned int Number(const std::string& name) {
				std::string lowered = Lower(name);
				for (size_t i = 0; i < heard.size(); i++)
					if (Lower(heard[i].name) == lowered)
						return FirstFile + (unsigned int)i;
				heard.push_back({ name, false });
				return FirstFile + (unsigned int)(heard.size() - 1);
			}

			// Holding the guard. The file a number stands for, or NULL.
			File* For(unsigned int number) {
				if (number < FirstFile || number - FirstFile >= heard.size())
					return NULL;
				return &heard[number - FirstFile];
			}

			// Holding the guard. A file as it is offered: by its name without
			// its extension, unless another file in the folder has that name
			// too, as Ping.mp3 and Ping.wav do.
			std::string LabelOf(size_t index) {
				const std::string& name = heard[index].name;
				std::string stem = name.substr(0, name.rfind('.'));
				std::string lowered = Lower(stem);
				for (size_t i = 0; i < heard.size(); i++) {
					if (i == index || !heard[i].inFolder)
						continue;
					const std::string& other = heard[i].name;
					if (Lower(other.substr(0, other.rfind('.'))) == lowered)
						return name;
				}
				return stem;
			}
		};

		Files& TheFiles() {
			static Files files;
			return files;
		}
	}

	std::vector<Named> Offered() {
		std::vector<Named> all;
		for (const Named& named : Names)
			all.push_back(named);

		std::vector<Named> files;
		{
			Files& the = TheFiles();
			std::lock_guard<std::mutex> lock(the.guard);
			for (size_t i = 0; i < the.heard.size(); i++)
				if (the.heard[i].inFolder)
					files.push_back({ FirstFile + (unsigned int)i, the.LabelOf(i) });
		}
		std::sort(files.begin(), files.end(), [](const Named& a, const Named& b) {
			return InNameOrder(a.label, b.label);
		});
		all.insert(all.end(), files.begin(), files.end());
		return all;
	}

	std::string Key(unsigned int number) {
		std::string file = FileFor(number);
		return file.empty() ? std::string() : FilePrefix() + file;
	}

	unsigned int ByKey(const std::string& key) {
		std::string prefix = FilePrefix();
		if (Lower(key.substr(0, prefix.size())) != prefix)
			return 0;
		std::string name = key.substr(prefix.size());
		if (!IsSoundFile(name))
			return 0;
		Files& the = TheFiles();
		std::lock_guard<std::mutex> lock(the.guard);
		return the.Number(name);
	}

	bool InNameOrder(const std::string& a, const std::string& b) {
		size_t i = 0, j = 0;
		while (i < a.size() && j < b.size()) {
			bool digitA = a[i] >= '0' && a[i] <= '9';
			bool digitB = b[j] >= '0' && b[j] <= '9';
			if (digitA && digitB) {
				// Two numbers, by value: past their leading zeros, the one with
				// more digits is the greater, and of as many the first digit
				// that differs says which.
				size_t endA = i, endB = j;
				while (endA < a.size() && a[endA] >= '0' && a[endA] <= '9')
					endA++;
				while (endB < b.size() && b[endB] >= '0' && b[endB] <= '9')
					endB++;
				size_t fromA = i, fromB = j;
				while (fromA + 1 < endA && a[fromA] == '0')
					fromA++;
				while (fromB + 1 < endB && b[fromB] == '0')
					fromB++;
				if (endA - fromA != endB - fromB)
					return endA - fromA < endB - fromB;
				int compared = a.compare(fromA, endA - fromA, b, fromB, endB - fromB);
				if (compared != 0)
					return compared < 0;
				i = endA;
				j = endB;
				continue;
			}
			char lowA = Lowered(a[i]), lowB = Lowered(b[j]);
			if (lowA != lowB)
				return lowA < lowB;
			i++;
			j++;
		}
		if (a.size() - i != b.size() - j)
			return a.size() - i < b.size() - j;
		// Alike but for case or leading zeros: in an order of some kind, so
		// that a sort is the same every time.
		return a < b;
	}

	bool IsSoundFile(const std::string& name) {
		if (name.find_first_of("/\\:") != std::string::npos)
			return false;
		std::string lowered = Lower(name);
		return EndsWith(lowered, ".mp3") || EndsWith(lowered, ".wav");
	}

	std::string FileFor(unsigned int number) {
		Files& the = TheFiles();
		std::lock_guard<std::mutex> lock(the.guard);
		File* file = the.For(number);
		return file ? file->name : std::string();
	}

	void SetFilesInFolder(const std::vector<std::string>& names) {
		Files& the = TheFiles();
		std::lock_guard<std::mutex> lock(the.guard);
		for (File& file : the.heard)
			file.inFolder = false;
		for (const std::string& name : names)
			if (IsSoundFile(name))
				the.heard[the.Number(name) - FirstFile].inFolder = true;
		the.revision++;
	}

	bool InFolder(unsigned int number) {
		Files& the = TheFiles();
		std::lock_guard<std::mutex> lock(the.guard);
		File* file = the.For(number);
		return file && file->inFolder;
	}

	unsigned int FolderRevision() {
		Files& the = TheFiles();
		std::lock_guard<std::mutex> lock(the.guard);
		return the.revision;
	}

	std::string Label(unsigned int number) {
		if (number == 0)
			return "None";
		{
			Files& the = TheFiles();
			std::lock_guard<std::mutex> lock(the.guard);
			if (the.For(number))
				return the.LabelOf(number - FirstFile);
		}
		for (const Named& named : Offered())
			if (named.number == number)
				return named.label;
		return "Sound " + std::to_string(number);
	}

	Burst::Burst() : gathering(false), started(0), best(0), bestRank(0) {}

	void Burst::Offer(unsigned int sound, unsigned int rank, unsigned long nowMs) {
		if (sound == 0)
			return;
		std::lock_guard<std::mutex> lock(guard);
		if (!gathering) {
			gathering = true;
			started = nowMs;
			best = sound;
			bestRank = rank;
		} else if (rank < bestRank) {
			best = sound;
			bestRank = rank;
		}
	}

	unsigned int Burst::Take(unsigned long nowMs) {
		std::lock_guard<std::mutex> lock(guard);
		// Unsigned, so a clock that has wrapped still counts up from the start.
		if (!gathering || nowMs - started < BurstMs)
			return 0;
		gathering = false;
		return best;
	}
}
