#include "ItemForgeMatch.h"

namespace ItemForge {
	namespace {
		int MapColor(unsigned int color) {
			return color < MapIcon::PaletteSize ? (int)color : UNDEFINED_COLOR;
		}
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

	Matcher::Matcher(const Filter& filter, const ItemFilterSettings& settings) :
			compiled(filter, settings) {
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
