#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "../../Catalogue/Source.h"
#include "../../ItemTables.h"
#include "ItemSample.h"

/*
 * What a change to the Forge's filter would hide that a player sees now, and
 * whether that is enough to ask about before it is saved.
 *
 * It goes by what comes of the change and not by the rules in it. Items made up
 * to stand for everything that drops are put to the filter in force and to the
 * one being saved, and what the first shows and the second hides is what is lost.
 * So a rule taken away that kept items shown counts as much as one that hides
 * them, and something hidden all along is never asked about.
 *
 * Losing any one item that is prized is worth asking about: what the Simulator's
 * presets rank highest, every unique of treasure class 87, and the charms,
 * jewels, rings, amulets, keys, organs and tokens a rule for magic or plain items
 * takes along without a word. Of the rest it takes most of the uniques, most of
 * the set items or more than half of everything, since a filter that hides rare
 * weapons or plain armour hides a good part of what drops and means to.
 *
 * Pure, so it can be tested without the game.
 */
namespace HideGuard {
	// In the order they are said.
	enum Kind {
		Runes,
		HighUniques,	// of treasure class 87, the rarest there are
		Uniques,		// the others
		SetItems,
		Charms,
		Jewelry,		// jewels with them
		Tokens,			// and the keys, organs and essences
		Others,
		KindCount
	};

	// An item to try a filter on, unidentified where it can be, as it drops.
	struct Probe {
		unsigned int kind;		// a Kind
		bool prized;
		std::string name;
		std::unique_ptr<ItemSample::Sample> sample;
	};

	// The items, those of a kind with the most prized first. bases are the rows of
	// the game's tables by item code, and have to outlive what is made of them;
	// uniques and sets are the catalogues'.
	std::vector<Probe> Probes(const std::map<std::string, ItemAttributes*>& bases,
		const std::vector<Catalogue::Source>& uniques,
		const std::vector<Catalogue::Source>& sets);

	// Whether an item is hidden, and which of the Forge's rules decided about it
	// where one did. Where none did it was the filter file.
	struct Judged {
		bool hidden;
		bool byRule;
		unsigned int group, rule;

		Judged() : hidden(false), byRule(false), group(0), rule(0) {}
		Judged(bool hidden, bool byRule, unsigned int group, unsigned int rule) :
			hidden(hidden), byRule(byRule), group(group), rule(rule) {}
	};

	struct Losses {
		struct OfKind {
			unsigned int shown;			// how many are shown as it is
			unsigned int lost;			// and how many of those would be hidden
			std::vector<std::string> names;		// of those lost, the most prized first

			OfKind() : shown(0), lost(0) {}
		};
		OfKind kinds[KindCount];
		bool prized;			// any one of those lost is

		// What hides the most of them, going by those that are prized where any is,
		// and whether anything else hides some.
		Judged by;
		bool byOthers;

		Losses() : prized(false), byOthers(false) {}

		unsigned int Lost() const;
		bool WorthAsking() const;
	};

	// before and after hold what was made of each probe, in the probes' order.
	Losses Weigh(const std::vector<Probe>& probes, const std::vector<Judged>& before,
		const std::vector<Judged>& after);

	// The same, of what one rule hides and nothing else does.
	Losses WeighRule(const std::vector<Probe>& probes, const std::vector<Judged>& before,
		const std::vector<Judged>& after, unsigned int group, unsigned int rule);

	// What is lost, a line for each kind of it: "Every rune, including Zod Rune and
	// Cham Rune".
	std::vector<std::string> Lines(const Losses& losses);

	// The same in a few words: "every rune, 3 charms and 812 other kinds of item".
	std::string Summary(const Losses& losses);
}
