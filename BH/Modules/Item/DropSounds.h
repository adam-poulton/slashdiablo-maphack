#pragma once
#include <mutex>
#include <string>
#include <vector>

/*
 * The sounds an item can be given to make as it drops, and which of several is
 * made when several drop at once.
 *
 * A sound is one of the game's own, by its row in sounds.txt, which is the
 * number the game plays it by. The ones offered by name are a few that are
 * short and told apart easily; any other row can still be kept, and is played.
 *
 * Pure, so it can be tested without the game.
 */
namespace DropSounds {
	struct Named {
		unsigned int number;	// the row in sounds.txt (1.13c)
		const char* label;		// as it is offered
	};

	// The sounds offered by name, in the order they are offered.
	const std::vector<Named>& Offered();

	// What a sound is called: "None" for no sound, and "Sound 123" for one that
	// is not among those offered.
	std::string Label(unsigned int number);

	// How long after the first drop of a burst its sound is made. A monster's
	// drops arrive in a few packets one after another, and this is long enough
	// to have heard about all of them.
	const unsigned long BurstMs = 120;

	/*
	 * The drops of one burst, of which one sound is made: that of the best
	 * ranked, the lowest rank being the best, and the first of those that tie.
	 *
	 * Offered from wherever a drop is judged and taken on the game loop, which
	 * need not be one thread.
	 */
	class Burst {
		public:
			Burst();

			void Offer(unsigned int sound, unsigned int rank, unsigned long nowMs);

			// The sound to make now, or 0 while there is none or the burst is
			// still gathering.
			unsigned int Take(unsigned long nowMs);

		private:
			std::mutex guard;
			bool gathering;
			unsigned long started;
			unsigned int best, bestRank;
	};
}
