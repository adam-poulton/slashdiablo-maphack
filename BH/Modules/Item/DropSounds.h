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
 * Or it is a file of the player's own in the sounds folder beside BH.dll,
 * numbered from FirstFile on, past any row the game has, in the order BH first
 * hears of it. That number lasts only while BH runs: a filter keeps a file by
 * its key.
 *
 * Pure, so it can be tested without the game.
 */
namespace DropSounds {
	struct Named {
		unsigned int number;	// the row in sounds.txt (1.13c), or a file's number
		std::string label;		// as it is offered
	};

	// The sounds offered by name, in the order they are offered: the game's,
	// then the files the sounds folder holds, in name order.
	std::vector<Named> Offered();

	// What a sound is called: "None" for no sound, a file's name without its
	// extension, whether or not the folder holds it, with its extension only
	// where another file in the folder has the same name, and "Sound 123" for
	// one of the game's that is not among those offered.
	std::string Label(unsigned int number);

	// Whether one name comes before another as a person would order them: by
	// letter whatever its case, and a run of digits by the number it is, so
	// that AlertSound2 comes before AlertSound10.
	bool InNameOrder(const std::string& a, const std::string& b);

	// How a filter keeps a file, as "sounds/Name.mp3", or "" for one of the
	// game's, which a filter keeps by number.
	std::string Key(unsigned int number);

	// The sound a key names, matched whatever its case, or 0 for none. A file is
	// given its number here if it has none yet, whether or not the folder holds
	// it, so that a filter naming a file it does not have keeps naming it.
	unsigned int ByKey(const std::string& key);

	const unsigned int FirstFile = 0x10000;

	// The folder beside BH.dll that the player's own sounds are read from, and
	// what a file's key starts with.
	const char* const FileFolder = "sounds";

	// Whether a file can be offered: an .mp3 or a .wav, by a name with no
	// folder in it.
	bool IsSoundFile(const std::string& name);

	// The name of the file a number stands for, or "" for any other sound.
	std::string FileFor(unsigned int number);

	// The files the folder holds, as it was last read, which are the ones
	// offered and the ones played. Each read counts as a new revision, so that
	// a file decoded before it is decoded again.
	void SetFilesInFolder(const std::vector<std::string>& names);
	bool InFolder(unsigned int number);
	unsigned int FolderRevision();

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
