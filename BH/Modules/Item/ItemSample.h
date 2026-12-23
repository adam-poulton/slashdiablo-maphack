#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "../../Constants.h"
#include "../../ItemTables.h"
#include "ConditionRows.h"
#include "FilterContext.h"
#include "ItemFacts.h"
#include "ItemForge.h"

struct ItemFilterSettings;

/*
 * An item made up to show what a rule would make of one.
 *
 * A rule is previewed before anything it matches has dropped, so there has to
 * be an item to show it on. This one is put together from what the rule's own
 * rows ask for: the first item they name, of the quality they ask, ethereal and
 * socketed as they ask, at the level and with the stats they ask. What they do
 * not ask is as it is on an item that has just dropped, so one that can be
 * identified has not been. It is an item the rows would match, which is all it
 * has to be: whether a rule matches a real item is not what a preview answers.
 *
 * Pure. What the game's tables say of a base is handed in.
 */
namespace ItemSample {
	// What the tables hold for an item code, or NULL for one they do not hold.
	typedef std::function<ItemAttributes*(const std::string& code)> Lookup;

	// A level a sample is given where the rows do not ask for one: high enough
	// that nothing a rule usually asks of a level rules it out.
	const unsigned int DefaultLevel = 85;

	class Sample {
		public:
			Sample(const ConditionRows::Rows& rows, const Lookup& lookup);

			// The item, for a rule to be judged against.
			const ItemFacts& Facts() const { return facts; }

			// Whether the rows named an item the tables hold. Otherwise the
			// sample is an item of no particular kind.
			bool Known() const { return known; }

			// A world for the item to be judged in: the game, the difficulty and the
			// character the rows ask for, or else an expansion game in Hell with a
			// character far enough on that nothing a rule usually asks of one rules
			// the item out. The filter hides nothing more than it always does.
			FilterContext Context() const;

			// What the item is called before any rule has a say.
			const std::string& Name() const { return name; }

			// What each token a label can hold stands for on this item, by the
			// token's name without its percent signs.
			std::map<std::string, std::string> Values() const;

		private:
			Sample(const Sample&);
			Sample& operator=(const Sample&);

			struct Held : StatSource {
				std::vector<StatEntry> entries;
				int Stat(unsigned int stat, unsigned int sub) const override;
				const std::vector<StatEntry>& Stats() const override { return entries; }
			};

			void Become(const std::string& code, const Lookup& lookup);

			ItemAttributes blank;		// the row of an item of no particular kind
			Held stats;
			Held characterStats;
			ItemFacts facts;
			FilterContext world;
			std::string name;
			bool known;
	};

	// A label or a description as the game would write it: each token it holds
	// swapped for what it stands for, and each colour for the game's code for
	// it. A token nothing is given for is left as it is written.
	std::string Fill(const std::string& text, const std::map<std::string, std::string>& values);

	// The colour the game writes an item's name in as it lies on the ground, where
	// its label names none. A plain one with sockets, or that is ethereal, is grey.
	TextColor GroundColor(const ItemFacts& facts);

	// What a rule shows the sample as.
	struct Shown {
		std::string label;			// as the game would write it, colour codes and all
		TextColor color;			// its GroundColor()
		std::string description;
		ItemForge::Look look;
	};

	// The sample as the rule would show it were the rule the one to claim it,
	// whatever the rule's own condition and the rules ahead of it would say.
	// Every name part of the filter that the sample matches has its say.
	Shown Show(const ItemForge::Filter& filter, const ItemForge::Rule& rule,
		const Sample& sample, const ItemFilterSettings& settings);

	// The same of a rule of a filter that is already made ready, for one that is asked
	// of many of its rules.
	Shown Show(ItemForge::Compiled& filter, unsigned int group, unsigned int rule,
		const Sample& sample);
}
