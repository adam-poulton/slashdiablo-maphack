#include "ItemForgeMatch.h"
#include <algorithm>

namespace ItemForge {
	namespace {
		int MapColor(unsigned int color) {
			return color < MapIcon::PaletteSize ? (int)color : UNDEFINED_COLOR;
		}

		bool IsColor(int color) {
			return color >= 0 && color < (int)MapIcon::PaletteSize;
		}

		// How far the older filter's largest box reaches from its middle: the
		// border's is 8 pixels across, the map colour's 6, the dot's 4 and the
		// pixel's 2.
		const unsigned int Reach = 4;
	}

	bool Pings(const Look& look) {
		return look.marker.Draws() || look.notify >= 0 || look.sound != 0;
	}

	Action ActionFor(const Look& look) {
		Action action;
		action.marker = &look.marker;
		// The marker is what is drawn. Its colours are given as the older filter's
		// box as well for what reads a rule's colour without drawing it, as the
		// shop does to tint an item it highlights.
		if (look.marker.DrawsIcon()) {
			action.colorOnMap = MapColor(look.marker.fillColor);
			action.borderColor = MapColor(look.marker.borderColor);
		}
		action.notifyColor = look.notify == NotifyOff ? DEAD_COLOR :
			look.notify == NotifyDefault ? UNDEFINED_COLOR : look.notify;
		action.pingLevel = look.pingLevel;
		action.noTracking = look.noTracking;
		action.sound = look.sound;
		action.stopProcessing = true;
		return action;
	}

	MapIconStyle MarkerFor(const std::vector<const Action*>& actions, unsigned int pingLevel) {
		MapIconStyle marker = Look().marker;
		int rings[Reach];		// the colour of each ring, from the middle out
		std::fill(rings, rings + Reach, (int)UNDEFINED_COLOR);

		for (const Action* action : actions) {
			if (action->pingLevel > pingLevel)
				continue;
			if (action->marker) {
				marker = *action->marker;
				continue;
			}
			const int boxes[Reach] = { action->pxColor, action->dotColor,
				action->colorOnMap, action->borderColor };
			for (int box = Reach - 1; box >= 0; box--)
				if (IsColor(boxes[box]))
					std::fill(rings, rings + box + 1, boxes[box]);
			if (IsColor(action->lineColor)) {
				marker.line = true;
				marker.lineColor = action->lineColor;
			}
		}

		unsigned int outer = Reach;
		while (outer > 0 && !IsColor(rings[outer - 1]))
			outer--;
		if (outer == 0)
			return marker;
		unsigned int inner = outer;
		while (inner > 0 && rings[inner - 1] == rings[outer - 1])
			inner--;

		marker.icon = MapIcon::Square;
		marker.size = outer;
		marker.fillColor = rings[inner ? inner - 1 : 0];
		marker.borderColor = inner ? rings[outer - 1] : MapIcon::NoColor;
		marker.borderWidth = inner ? outer - inner : MapIcon::MinBorder;
		return marker;
	}

	RuleMatch MatchFor(const Verdict& verdict, const Action* action, unsigned int pingLevel) {
		RuleMatch match;
		// One rule decided, so there is no order between a rule that kept the
		// item and one that hid it to recover.
		if (verdict.hide) {
			match.ignoreIndex = 0;
			match.blocked = true;
			return match;
		}
		match.keepIndex = 0;
		if (!action || !Pings(verdict.look))
			return match;

		// Handed on whatever the ping level, as the older filter's are: whoever
		// shows an action checks its level against the one in force.
		match.mapActions.push_back(action);
		if (action->pingLevel > pingLevel)
			return match;
		match.showOnMap = true;
		match.color = action->notifyColor;
		match.noTracking = action->noTracking;
		match.pingLevel = (int)action->pingLevel;
		match.sound = action->sound;
		match.soundRank = action->soundRank;
		return match;
	}

	Matcher::Matcher(const Filter& filter, const ItemFilterSettings& settings,
			Readings* readings) : compiled(filter, settings, readings) {
		const Filter& source = compiled.Source();
		for (const Group& group : source.groups) {
			looks.push_back(std::vector<Look>());
			for (const Rule& rule : group.rules)
				looks.back().push_back(Resolve(source, rule));
		}
		// Only once every look is where it will stay, since an action points at
		// its look.
		for (const std::vector<Look>& inGroup : looks) {
			actions.push_back(std::vector<Action>());
			for (const Look& look : inGroup)
				actions.back().push_back(ActionFor(look));
		}
		// A rule's sound ranks by where its tier stands among the tiers, and a
		// rule in no tier after every one of them.
		for (unsigned int g = 0; g < source.groups.size(); g++) {
			for (unsigned int r = 0; r < source.groups[g].rules.size(); r++) {
				unsigned int rank = (unsigned int)source.tiers.size();
				for (unsigned int t = 0; t < source.tiers.size(); t++)
					if (source.tiers[t].name == source.groups[g].rules[r].tier)
						rank = t;
				actions[g][r].soundRank = rank;
			}
		}
	}

	bool Matcher::Judge(const ItemFacts& facts, const FilterContext& context,
			unsigned int pingLevel, RuleMatch& match, Verdict& verdict) {
		Verdict judged = compiled.Judge(facts, context);
		if (!judged.claimed)
			return false;
		match = MatchFor(judged, &actions[judged.group][judged.rule], pingLevel);
		verdict = judged;
		return true;
	}
}
