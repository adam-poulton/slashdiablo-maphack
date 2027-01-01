#pragma once
#include "../../Constants.h"
#include "../../D2Ptrs.h"
#include "../../Config.h"
#include "../../MPQInit.h"
#include "../../BH.h"
#include <cstdlib>
#include <regex>
#include "ItemFacts.h"

#include "ItemFilter.h"
#include "DropSounds.h"
#include "HideGuard.h"
#include "ItemForge.h"
#include "ItemForgeShared.h"

extern std::map<std::string, int> UnknownItemCodes;

extern vector<pair<string, string>> rules;

extern map<string, string> condition_group;

namespace ItemDisplay {
	void InitializeItemRules();
	void UninitializeItemRules();
	bool UntestedSettingsUsed();

	// The filter the Forge edits, which is put to an item ahead of the rules
	// above, and whether it is put to items at all.
	ItemForge::Shared& ForgeFilter();
	bool& ForgeEnabled();

	// Whether an item makes its rule's sound as it drops, and the drops waiting
	// to have one made for them.
	bool& DropSoundsEnabled();
	DropSounds::Burst& DropSoundBurst();

	// Has a sound made as the game loop next comes round, for whoever wants to
	// hear one from another thread, and gives up the sound that is due: that
	// one, or else a burst of drops'. 0 for none.
	void PlaySoundSoon(unsigned int sound);
	unsigned int TakeSoundDue(unsigned long nowMs);

	// What stops parts of the Forge's filter being used, as the filter was when
	// items were last judged by it.
	std::vector<ItemForge::Problem> ForgeProblems();

	// What a condition is read against, for whoever reads one outside the rules:
	// the skills a player has said are worth counting, and what the tables hold.
	const ItemFilterSettings& FilterSettings();
}

/*
 * What both filters make of one item, whichever way it reached them.
 *
 * The Forge's rules are asked first. An item one of them claims is that rule's
 * and the rules of the filter source are not asked about it at all; any other
 * item is theirs, exactly as it would be with no Forge. forge is given what the
 * Forge decided, which says whether it claimed the item.
 */
RuleMatch MatchItem(const ItemFacts &facts, const FilterContext &context,
		unsigned int pingLevel, ItemForge::Verdict *forge = NULL);

/*
 * How one item came to be shown as it is: which filter had the say, and what
 * of it.
 *
 * For the Forge that is the rule that claimed the item and the name parts that
 * were done to its name. For the filter source it is the line that had the last
 * say: the one that hid the item, or else the last to write its name.
 */
struct ItemTrace {
	bool judged;				// false where there was no item to judge
	std::string item;			// what the game calls it
	std::string code;			// and what its tables do, "uap"
	TextColor color;			// what the game writes it in, where the label names no colour
	bool forge;					// a rule of the Forge's claimed it
	bool hidden;
	unsigned int group, rule;	// which rule, where one of the Forge's did
	std::vector<unsigned int> nameParts;
	std::string label;			// as the game writes it, colour codes and all
	std::string description;

	// The file the filter source was read from, where it had the say, and the
	// line of it that did: its number, counted from 1, and what it says. 0 and
	// nothing where no line did.
	std::string file;
	int lineNumber;
	std::string line;

	MapIconStyle marker;		// on the automap, at the ping level in force
	// The least ping level that draws more than that, or 0 where none does.
	unsigned int markedFrom;

	ItemTrace() : judged(false), color(White), forge(false), hidden(false), group(0), rule(0),
			lineNumber(0), markedFrom(0) {
		marker.icon = MapIcon::None;
	}
};

// These are for the Forge, and are what its filter makes of an item as the
// filter is being edited: what is unsaved in it is not yet what the game judges
// items by.
//
// The trace of an item that is made up: values is what each token of a label
// stands for on it, by the token's name, with what the game calls it as NAME.
ItemTrace TraceSample(const ItemFacts &facts, const FilterContext &context,
		const std::map<std::string, std::string> &values);

// The world a made up item is judged in: its own, under the filter level set and in
// the kind of game being played.
FilterContext SampleContext(const ItemSample::Sample &sample);

// What saving the Forge's filter as it is being edited would hide that is shown now,
// and what of that is down to one of its rules. They go by the rules whether or not
// the Forge's are in use, since saved they are there for when they are. Nothing is
// lost before the game's tables are read.
HideGuard::Losses LossesOnSaving();
HideGuard::Losses LossesOnSaving(unsigned int group, unsigned int rule);

// The trace of an item in the world.
ItemTrace TraceItem(UnitItemInfo *uInfo);

// Keeps the trace of the item the pointer is on, for whoever asks afterwards
// what was last pointed at: by then the pointer has moved on. It is traced again
// as the rules change, while the item is still there.
void NoteItemPointedAt(UnitItemInfo *uInfo);
ItemTrace LastItemPointedAt();
void HandleUnknownItemCode(char *code, char *tag);

/*
 * What the rules make of an item in the world.
 *
 * Each is worked out once for an item and kept until the item changes. They are
 * three questions rather than one because they are wanted in different places
 * and at different rates: every item on the ground is named on every frame,
 * every item in every room is asked about the automap on every frame, and a
 * description is wanted only for the one item being looked at.
 *
 * The map actions come back as a copy of a short list of pointers rather than
 * as a reference into what is kept, because naming an item goes back through
 * the game and returns here, and what is kept may have moved by then.
 */
void GetItemName(UnitItemInfo *uInfo, string &name);
std::string GetItemDescription(UnitItemInfo *uInfo);
std::vector<const Action*> GetItemMapActions(UnitItemInfo *uInfo);

// Everything the rules decided about the item, under the filter level in force:
// whether it is shown or hidden, and the colour a notification about it is in.
RuleMatch GetItemMatch(UnitItemInfo *uInfo);

// Forgets what was worked out about every item, for when the rules or the
// settings they were worked out under have changed.
void ResetItemVerdicts();

// The same, for the parts of the world a rule reads that change while a game is
// being played: how far the character has got and where they are standing.
void ForgetVerdictsIfWorldChanged();

// Counts the times what was worked out has been forgotten, by either of the
// two above. Something keeping answers of its own about items can tell from it
// that they were reached under rules or a world that are no longer in force.
unsigned int ItemVerdictsGeneration();
void SubstituteNameVariables(UnitItemInfo *uInfo, string &name, const string &action_name);
BYTE GetRequiredLevel(UnitAny* item);
