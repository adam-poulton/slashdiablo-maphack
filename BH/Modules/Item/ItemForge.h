#pragma once
#include <memory>
#include <string>
#include <vector>
#include "../../Drawing/MapIcon/MapIconStyle.h"
#include "FilterContext.h"
#include "ItemFacts.h"

struct ItemFilterSettings;

/*
 * The item filter the Forge edits: rules, the tiers they take their look from,
 * and the parts a name is built out of.
 *
 * It is laid over the filter BH.cfg holds and does not replace it. An item is
 * put to these rules first. The first rule it matches claims it, and everything
 * said about the item from then on is said here; an item no rule claims is the
 * older filter's, exactly as it was before there was this one.
 *
 * A rule shows an item or hides it. One that shows it takes its look from its
 * tier, each part of which the rule can set for itself instead. What the item
 * is called is worked out in two steps: every name part the item matches
 * changes the name in turn, and the rule's label is then written around the
 * result, wherever the label says %NAME%.
 *
 * A condition is text in the grammar a BH.cfg line is written in, and is read
 * by the same code, so a condition means here what it means there.
 *
 * Pure, so it can be tested without the game. A label and a description are
 * handed back with their tokens still in them, for the caller to fill in from
 * the item.
 */
namespace ItemForge {
	// What a notification about an item is said in, where it is not a colour.
	const int NotifyDefault = -1;	// the colour of the item's quality
	const int NotifyOff = -2;		// nothing is said
	const unsigned int NotifyColors = 16;

	// The levels "Ping tiers <=" chooses between.
	const unsigned int MaxPingLevel = 9;

	// How an item a rule shows is shown.
	struct Look {
		std::string label;			// what the item is called, around %NAME%
		MapIconStyle marker;		// on the automap; an icon of None with no line is no marker
		int notify;					// a text colour, NotifyDefault or NotifyOff
		unsigned int sound;			// the game's number for it, 0 for none
		unsigned int pingLevel;
		bool noTracking;			// kept out of the run tracker's drops

		Look();

		bool operator==(const Look& other) const;
		bool operator!=(const Look& other) const { return !(*this == other); }
	};

	// The parts of a look a rule can take from its tier or set for itself.
	enum Part {
		Label = 1 << 0,
		Icon = 1 << 1,			// the marker's icon, size, fill and border
		Line = 1 << 2,			// the marker's line and its colour
		Notify = 1 << 3,
		Sound = 1 << 4,
		PingLevel = 1 << 5,
		NoTracking = 1 << 6,
		AllParts = (1 << 7) - 1
	};

	// Copies the parts named from one look onto another.
	void CopyParts(const Look& from, unsigned int parts, Look& onto);

	struct Tier {
		std::string name;		// what rules know it by, so no two share one
		Look look;

		bool operator==(const Tier& other) const {
			return name == other.name && look == other.look;
		}
	};

	struct Rule {
		std::string name;		// empty for one called by its condition
		bool enabled;
		std::string condition;	// empty for every item
		bool hide;

		std::string tier;		// empty for a rule that sets its whole look
		unsigned int sets;		// the Parts set here and not taken from the tier
		Look look;				// read only for the parts in sets

		std::string description;
		bool plainName;			// the name as the game gives it, past the name parts
		bool locked;			// kept as it is and where it is, as ItemForgeLocks has it

		Rule();

		bool operator==(const Rule& other) const;
		bool operator!=(const Rule& other) const { return !(*this == other); }
	};

	// Rules kept together under a name, switched on and off together and locked
	// together. A group asks nothing of an item itself.
	struct Group {
		std::string name;
		bool enabled;
		bool locked;			// and every rule in it with it
		std::vector<Rule> rules;

		Group() : enabled(true), locked(false) {}

		bool operator==(const Group& other) const {
			return name == other.name && enabled == other.enabled && locked == other.locked &&
				rules == other.rules;
		}
	};

	// What a name part does to the name as the parts before it left it.
	enum NameChange {
		Colour,		// text is a colour's name, which the name is then written in
		Prefix,		// text goes in front
		Suffix,		// text goes after
		Around,		// text goes round it, with %NAME% in it where the name goes
		Replace,	// text is the name
		NameChangeCount
	};

	struct NamePart {
		std::string name;
		bool enabled;
		std::string condition;
		unsigned int change;		// a NameChange
		std::string text;
		std::string description;	// a line added to the item's description

		NamePart() : enabled(true), change(Prefix) {}

		bool operator==(const NamePart& other) const {
			return name == other.name && enabled == other.enabled &&
				condition == other.condition && change == other.change &&
				text == other.text && description == other.description;
		}
	};

	// An item the filter is tried on. It decides nothing.
	struct TestItem {
		std::string name;		// empty for one called by what it is
		std::string item;		// what it is, in a condition's grammar

		bool operator==(const TestItem& other) const {
			return name == other.name && item == other.item;
		}
	};

	struct Filter {
		std::vector<Tier> tiers;
		std::vector<NamePart> nameParts;
		std::vector<Group> groups;
		std::vector<TestItem> testItems;

		bool operator==(const Filter& other) const {
			return tiers == other.tiers && nameParts == other.nameParts &&
				groups == other.groups && testItems == other.testItems;
		}
		bool operator!=(const Filter& other) const { return !(*this == other); }
	};

	// Puts a filter in the one form it is judged, compared and kept in. Names
	// lose the spaces around them, a tier with no name or a name already taken
	// is given one, a level or a colour out of range is brought into it, and a
	// rule naming no tier or one that is not there sets its whole look.
	void Normalize(Filter& filter);

	// The same for a look, and for one of a filter's name parts, rules or the
	// items it is tried on: the form it is given by Normalize() of the filter it
	// is in, so one can be told to have changed without normalizing the whole
	// filter. A rule's tier is looked for among the filter's tiers. A tier has no
	// such one, since a tier's name turns on the names of those before it.
	void NormalizeLook(Look& look);
	void Normalize(NamePart& part);
	void Normalize(const Filter& filter, Rule& rule);
	void Normalize(TestItem& test);

	// What a new install starts with: the tiers and the name parts that give an
	// item the look the filter BH ships with gives it, and no rules or test items.
	Filter Defaults();

	const Tier* FindTier(const Filter& filter, const std::string& name);

	// How many rules take their look from the tier.
	unsigned int RulesUsing(const Filter& filter, const std::string& tier);

	// Renames a tier and every rule's mention of it. False, changing nothing,
	// where there is no such tier or the new name is empty or taken.
	bool RenameTier(Filter& filter, const std::string& from, const std::string& to);

	// Takes a tier out. Its rules keep the look they had, each now setting the
	// whole of it. False where there is no such tier.
	bool RemoveTier(Filter& filter, const std::string& name);

	// The look a rule shows an item with: its tier's, with the parts it sets
	// laid over.
	Look Resolve(const Filter& filter, const Rule& rule);

	// The colours a label can name, as COLOR_REPLACEMENTS has them.
	const std::vector<std::string>& ColorNames();

	// The name with one part's change made to it. A colour that is not one of
	// ColorNames() changes nothing.
	std::string ApplyNamePart(const NamePart& part, const std::string& name);

	// What a part's text becomes as the part is turned from one change to another,
	// so that what was written is kept where it still says something: text ahead of
	// the name, after it or in its place is put round it by adding %NAME% to it, and
	// text round it leaves the side the new change writes on. A colour's name is no
	// text, so to or from one nothing is kept, but for a colour put round the name.
	std::string CarryText(unsigned int from, unsigned int to, const std::string& text);

	// Whether a part is written round the name and never says where the name goes,
	// which leaves the name out.
	bool LosesName(const NamePart& part);

	// A label written around a name: the name wherever the label says %NAME%.
	// A label that never says it is the whole of what the item is called.
	std::string WrapLabel(const std::string& label, const std::string& name);

	// Something about a filter that stops part of it being used.
	struct Problem {
		enum Where { InRule, InNamePart };

		Where where;
		unsigned int group;		// the rule's group
		unsigned int index;		// the rule in its group, or the name part
		std::string message;	// in words, for whoever wrote the condition
	};

	// What was decided about one item.
	struct Verdict {
		bool claimed;			// false for an item left to the older filter
		bool hide;
		unsigned int group, rule;	// which rule claimed it

		Look look;
		std::string label;			// tokens still in it; %NAME% is the game's name
		std::string description;	// tokens still in it
		std::vector<unsigned int> nameParts;	// the name parts that applied, in order

		Verdict() : claimed(false), hide(false), group(0), rule(0) {}
	};

	/*
	 * Conditions as they were read, by their text, for filters made ready one
	 * after another that have most of their conditions in common: each reads
	 * only those the others have not.
	 *
	 * A filter made ready with them shares what it reads with them and with
	 * every other filter made ready with them, so they are all for the one
	 * thread. Each is read against the ItemFilterSettings it was first read
	 * against, so whoever keeps them clears them when those change. One no
	 * filter holds any longer is let go of as the next filter is made ready.
	 */
	class Readings {
		public:
			Readings();
			~Readings();

			void Clear();
			size_t Size() const;

		private:
			Readings(const Readings&);
			Readings& operator=(const Readings&);

			friend class Compiled;
			struct Impl;
			std::unique_ptr<Impl> impl;
	};

	/*
	 * A filter made ready to judge items by.
	 *
	 * Reading a condition is the dear part and is done once here, or not at all
	 * for one readings already holds. A condition that cannot be read stops what
	 * it belongs to from ever matching, and is listed in Problems(): the older
	 * filter passes over what it cannot read and matches on the rest, which for
	 * a rule that hides things is a rule hiding more than was asked.
	 *
	 * An item is tried only against what could match one of its base, where the
	 * settings say what bases there are.
	 *
	 * Holds its own copy of the filter, so it is not tied to the one it was
	 * made from. Not for two threads at once: judging reuses working space the
	 * conditions keep.
	 */
	class Compiled {
		public:
			Compiled(const Filter& filter, const ItemFilterSettings& settings,
				Readings* readings = NULL);
			~Compiled();

			const Filter& Source() const;
			const std::vector<Problem>& Problems() const;

			Verdict Judge(const ItemFacts& facts, const FilterContext& context);

			// What one rule makes of an item, as though it had claimed it: whatever
			// its own condition, its switch and the rules ahead of it would say.
			Verdict ClaimedBy(unsigned int group, unsigned int rule, const ItemFacts& facts,
				const FilterContext& context);

		private:
			Compiled(const Compiled&);
			Compiled& operator=(const Compiled&);

			struct Impl;
			std::unique_ptr<Impl> impl;
	};
}
