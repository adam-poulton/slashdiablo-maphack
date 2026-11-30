#include "DropSounds.h"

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
	}

	const std::vector<Named>& Offered() {
		static const std::vector<Named> offered(Names, Names + sizeof(Names) / sizeof(Names[0]));
		return offered;
	}

	std::string Label(unsigned int number) {
		if (number == 0)
			return "None";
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
