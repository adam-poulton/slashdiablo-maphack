#include "BuffTimer.h"
#include <algorithm>

namespace BuffTimer {

bool CameFrom(const Cast& cast, unsigned long long at) {
	return cast.seen && at >= cast.seenAt && at - cast.seenAt <= CastWindowMs;
}

namespace {
	// A skill takes no more points than this.
	const int kMostPoints = 20;
	// The quests of one difficulty give this many: one each from the Den of
	// Evil and Radament, and two from Izual.
	const int kQuestPoints = 4;
	// Howl, which Shout needs, takes one.
	const int kHowlPoints = 1;
	// The character level each cry opens at, from when it takes a point a level.
	const int kShoutOpens = 6;
	const int kBattleOrdersOpens = 24;
	const int kBattleCommandOpens = 30;
}

int WarCryPoints::In(WarCry cry) const {
	switch (cry) {
	case Shout: return shout;
	case BattleOrders: return battleOrders;
	default: return battleCommand;
	}
}

int WarCryPoints::InOthers(WarCry cry) const {
	return shout + battleOrders + battleCommand - In(cry);
}

WarCryPoints AssumedWarCries(int level, int difficultiesDone) {
	int spare = level - 1 + difficultiesDone * kQuestPoints - kHowlPoints;
	const auto put = [&spare, level](int opens) {
		const int points = (std::max)(0, (std::min)({ kMostPoints, level - opens + 1, spare }));
		spare -= points;
		return points;
	};
	WarCryPoints points;
	points.battleOrders = put(kBattleOrdersOpens);
	points.shout = put(kShoutOpens);
	points.battleCommand = put(kBattleCommandOpens);
	return points;
}

int GiverSynergy(WarCry cry, int cryLevel, const std::vector<WarCryPoints>& givers) {
	bool found = false;
	WarCryPoints giver;
	for (const WarCryPoints& points : givers) {
		if (points.In(cry) < 1 || points.In(cry) > cryLevel)
			continue;
		if (!found || points.In(cry) > giver.In(cry) ||
				(points.In(cry) == giver.In(cry) && points.InOthers(cry) < giver.InOthers(cry))) {
			giver = points;
			found = true;
		}
	}
	return found ? giver.InOthers(cry) : 0;
}

void Timers::Begin(unsigned int state, unsigned long long at, int frames) {
	if (frames <= 0) {
		BeginUntimed(state);
		return;
	}
	Timed begun;
	begun.at = at;
	begun.endsAt = at + (unsigned long long)frames * FrameMs;
	begun.guessed = false;
	timed[state] = begun;
}

void Timers::BeginGuessed(unsigned int state, unsigned long long at, const Origin& origin,
		int frames) {
	if (frames <= 0) {
		BeginUntimed(state);
		return;
	}
	const std::map<Origin, unsigned long long>::const_iterator known = learned.find(origin);
	Timed begun;
	begun.at = at;
	begun.endsAt = at + (known != learned.end() ? known->second
		: (unsigned long long)frames * FrameMs);
	begun.guessed = true;
	begun.origin = origin;
	timed[state] = begun;
}

void Timers::BeginUntimed(unsigned int state) {
	timed.erase(state);
}

void Timers::NewState(unsigned long long at) {
	newStateAt = at;
	newStateSeen = true;
	ended.clear();
}

void Timers::End(unsigned int state, unsigned long long now) {
	const std::map<unsigned int, Timed>::iterator over = timed.find(state);
	if (over == timed.end())
		return;
	const bool replaced = newStateSeen && (now < newStateAt || now - newStateAt <= SettleMs);
	if (!replaced && over->second.guessed && now > over->second.at) {
		Ended run;
		run.origin = over->second.origin;
		run.lasted = now - over->second.at;
		run.at = now;
		ended.push_back(run);
	}
	timed.erase(over);
}

void Timers::Settle(unsigned long long now, bool alive) {
	if (!alive) {
		ended.clear();
		return;
	}
	std::vector<Ended> waiting;
	for (const Ended& run : ended) {
		if (now - run.at >= SettleMs)
			learned[run.origin] = run.lasted;
		else
			waiting.push_back(run);
	}
	ended.swap(waiting);
}

void Timers::ForgetStates() {
	timed.clear();
	ended.clear();
	newStateSeen = false;
}

bool Timers::Remaining(unsigned int state, unsigned long long now, unsigned long long* ms) const {
	const std::map<unsigned int, Timed>::const_iterator running = timed.find(state);
	if (running == timed.end() || running->second.endsAt <= now)
		return false;
	*ms = running->second.endsAt - now;
	return true;
}

std::string Label(unsigned long long remainingMs) {
	const unsigned long long seconds = (remainingMs + 999) / 1000;
	if (seconds < 60)
		return std::to_string(seconds);
	if (seconds < 600) {
		const unsigned long long rest = seconds % 60;
		return std::to_string(seconds / 60) + (rest < 10 ? ":0" : ":") + std::to_string(rest);
	}
	return std::to_string(seconds / 60) + "m";
}

}
