#pragma once
#include <memory>
#include <vector>
#include "ItemFilter.h"
#include "ItemForge.h"

/*
 * What the Forge's rules decide about an item, said the way the older filter
 * says it.
 *
 * Everything that acts on a verdict reads a RuleMatch and the actions in it: the
 * automap, the drop notifications, the run tracker, the shop's highlights. So
 * that an item is treated alike whichever filter owns it, a rule here is given
 * an action of its own and its verdict is handed on as a match holding it.
 *
 * Pure, so it can be tested without the game.
 */
namespace ItemForge {
	// Whether a look puts an item on the map and says it has dropped: it has a
	// marker that draws, a colour of its own to be said in, or a sound.
	bool Pings(const Look& look);

	// The action a look amounts to. It points at the look's marker, so the look
	// has to outlive it.
	Action ActionFor(const Look& look);

	// What the actions that apply to an item draw on the map for it at a ping
	// level, as one marker, and a marker that draws nothing where they draw
	// nothing. The older filter stacks boxes, each covering the middle of those
	// before it: the outermost colour is the marker's border and the next one in
	// is its fill.
	MapIconStyle MarkerFor(const std::vector<const Action*>& actions, unsigned int pingLevel);

	// A verdict as a match. action is the claiming rule's, and is in the match
	// only where the rule's look pings.
	RuleMatch MatchFor(const Verdict& verdict, const Action* action, unsigned int pingLevel);

	// A filter made ready to judge by, with the action of every rule in it, its
	// conditions read as Compiled reads them.
	//
	// A match points into this, so whatever holds one has to let go of it before
	// this goes.
	class Matcher {
		public:
			Matcher(const Filter& filter, const ItemFilterSettings& settings,
				Readings* readings = NULL);

			const std::vector<Problem>& Problems() const { return compiled.Problems(); }

			// False for an item no rule claims, leaving both as they were.
			bool Judge(const ItemFacts& facts, const FilterContext& context,
				unsigned int pingLevel, RuleMatch& match, Verdict& verdict);

		private:
			Matcher(const Matcher&);
			Matcher& operator=(const Matcher&);

			Compiled compiled;
			std::vector<std::vector<Look>> looks;		// by group, then rule
			std::vector<std::vector<Action>> actions;
	};
}
