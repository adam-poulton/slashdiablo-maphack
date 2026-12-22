#include "SessionRows.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include "../Tracking/PlayFormat.h"

using namespace PlayFormat;
using ListRows::Heading;

namespace SessionRows {

namespace {
	const char* const kClasses[] = { "Amazon", "Sorceress", "Necromancer", "Paladin",
		"Barbarian", "Druid", "Assassin" };
	const char* const kDifficulties[] = { "Normal", "Nightmare", "Hell" };

	const unsigned long long kMinute = 60 * 1000;

	Row Pair(const std::string& name, const std::string& figure) {
		return { { name, figure }, false, false };
	}

	std::string ClassOf(unsigned int classId) {
		return classId < sizeof(kClasses) / sizeof(kClasses[0]) ? kClasses[classId] : "";
	}

	std::string DifficultyOf(unsigned int difficulty) {
		return difficulty < sizeof(kDifficulties) / sizeof(kDifficulties[0]) ?
			kDifficulties[difficulty] : "";
	}

	std::string GameLabel(const std::string& name) {
		return name.empty() ? "Single player" : name;
	}

	long long Net(const SessionModel::Game& game) {
		return (long long)game.gained - (long long)game.lost;
	}

	unsigned long long LengthOf(const SessionModel::Game& game, unsigned long long now) {
		const unsigned long long end = game.open ? now : game.leftAt;
		return end > game.joinedAt ? end - game.joinedAt : 0;
	}

	double RateOf(long long amount, unsigned long long ms) {
		return ms > 0 ? (double)amount / ((double)ms / 1000.0) : 0.0;
	}

	std::string Signed(long long amount) {
		return (amount >= 0 ? "+" : "") + Count(amount);
	}

	// How far through its level the character is, and how long the rest of it
	// takes at the rate the session has kept.
	std::string NextLevel(const SessionModel& model, unsigned long long now,
			const Level& level) {
		const unsigned long long experience = model.Games().back().experience;
		if (level.to <= level.from || experience < level.from || experience > level.to)
			return "";

		char text[64];
		sprintf_s(text, "%.1f%%", (double)(experience - level.from) * 100.0 /
			(double)(level.to - level.from));
		const double rate = model.PlayedRate(now);
		if (rate <= 0.0)
			return text;
		const double seconds = (double)(level.to - experience) / rate;
		// Past a hundred hours is not a wait worth putting a figure on.
		if (seconds > 360000.0)
			return text;
		return std::string(text) + ", " + ShortClock((unsigned long long)(seconds * 1000.0)) +
			" to go";
	}

	Row GameRow(const SessionModel::Game& game, unsigned int number, unsigned long long now) {
		const unsigned long long length = LengthOf(game, now);
		Row row = { std::vector<std::string>(GameColumns), false, false };
		row.cells[GameNumber] = std::to_string(number);
		row.cells[GameName] = GameLabel(game.name);
		row.cells[GameLength] = ShortClock(length);
		row.cells[GameExperience] = Signed(Net(game));
		row.cells[GameRate] = ShortRate(RateOf(Net(game), length));
		row.cells[GameLevel] = game.level > game.startLevel ?
			std::to_string(game.startLevel) + " - " + std::to_string(game.level) :
			std::to_string(game.level);
		return row;
	}

	// A count, or nothing where there is nothing to count: a column of zeroes
	// hides the figures in it.
	std::string Some(unsigned int count) {
		return count > 0 ? Count(count) : std::string();
	}

	std::string AreaLabel(const SessionModel& model, unsigned int area) {
		std::map<unsigned int, SessionModel::Area>::const_iterator known = model.Areas().find(area);
		if (known != model.Areas().end() && !known->second.name.empty())
			return known->second.name;
		return "Area " + std::to_string(area);
	}

	struct Run {
		std::string name;
		unsigned int difficulty;
		std::vector<unsigned int> games;	// latest first
	};

	Row AverageRow(const SessionModel& model, const Run& run) {
		unsigned int finished = 0;
		unsigned long long length = 0;
		long long net = 0;
		for (unsigned int index : run.games) {
			const SessionModel::Game& game = model.Games()[index];
			if (game.open)
				continue;
			finished++;
			length += LengthOf(game, 0);
			net += Net(game);
		}

		Row row = { std::vector<std::string>(GameColumns), false, true };
		// One game is its own average.
		if (finished < 2)
			return row;
		row.cells[GameName] = "Average of " + std::to_string(finished);
		row.cells[GameLength] = ShortClock(length / finished);
		row.cells[GameExperience] = Signed(net / (long long)finished);
		row.cells[GameRate] = ShortRate(RateOf(net, length));
		return row;
	}
}

std::string RunNameOf(const std::string& game) {
	size_t end = game.size();
	while (end > 0 && std::isdigit((unsigned char)game[end - 1]))
		end--;
	// A name that is nothing but a number is no kind of run but itself.
	if (end == 0)
		return game;
	while (end > 0 && std::string(" -_.#").find(game[end - 1]) != std::string::npos)
		end--;
	return game.substr(0, end);
}

std::string Who(const SessionModel& model) {
	const PlayEvents::Started& header = model.Header();
	std::string who = header.character;
	if (!model.Games().empty()) {
		who += ", level " + std::to_string(model.Games().back().level);
		const std::string named = ClassOf(header.classId);
		if (!named.empty())
			who += " " + named;
	}
	if (header.hardcore)
		who += " (Hardcore)";
	return who;
}

OverviewRows Overview(const SessionModel& model, unsigned long long now, const Level& level) {
	OverviewRows rows;
	if (!model.HasStarted())
		return rows;

	std::vector<Row>& play = rows.play;
	play.push_back(Heading("Session"));
	play.push_back(Pair("Session time", ShortClock(now)));
	play.push_back(Pair("Time played", ShortClock(model.PlayedMs(now))));
	play.push_back(Pair("Games", std::to_string(model.Games().size())));
	play.push_back(Pair("Deaths", std::to_string(model.Deaths())));
	const SessionModel::KillCounts& kills = model.KillTotals();
	play.push_back(Pair("Kills", Count(kills.Total())));
	play.push_back(Pair("Champions", Count(kills.Champions())));
	play.push_back(Pair("Uniques", Count(kills.Uniques())));
	play.push_back(Pair("Drops", std::to_string(model.Drops().size())));

	if (model.InGame()) {
		const SessionModel::Game& game = model.Games().back();
		const std::string difficulty = DifficultyOf(game.difficulty);
		play.push_back(Heading("This game"));
		play.push_back(Pair("Game", GameLabel(game.name)));
		if (!difficulty.empty())
			play.push_back(Pair("Difficulty", difficulty));
		play.push_back(Pair("Time", ShortClock(model.GameMs(now))));
		play.push_back(Pair("Experience", Signed(Net(game))));
		play.push_back(Pair("Per second", ShortRate(model.GameRate(now))));
		if (game.players > 0)
			play.push_back(Pair("Players", std::to_string(game.players)));
		if (game.deaths > 0)
			play.push_back(Pair("Deaths", std::to_string(game.deaths)));
	}

	std::vector<Row>& experience = rows.experience;
	const long long net = (long long)model.Gained() - (long long)model.Lost();
	experience.push_back(Heading("Experience"));
	experience.push_back(Pair("Gained", Count((long long)model.Gained())));
	if (model.Lost() > 0) {
		experience.push_back(Pair("Lost to deaths", Count((long long)model.Lost())));
		experience.push_back(Pair("Net", Signed(net)));
	}
	experience.push_back(Pair("Per second played", ShortRate(model.PlayedRate(now))));
	experience.push_back(Pair("With lobby time", ShortRate(model.SessionRate(now))));
	experience.push_back(Pair("Last minute", ShortRate(model.RecentRate(now, kMinute))));
	experience.push_back(Pair("Last five minutes", ShortRate(model.RecentRate(now, 5 * kMinute))));
	experience.push_back(Pair("Levels gained", std::to_string(model.LevelsGained())));
	if (!model.Games().empty()) {
		const std::string next = NextLevel(model, now, level);
		if (!next.empty())
			experience.push_back(Pair("Next level", next));
	}
	return rows;
}

std::vector<Row> Games(const SessionModel& model, unsigned long long now) {
	const std::vector<SessionModel::Game>& games = model.Games();

	// Latest game first, so a run is met in the order it was last played.
	std::vector<Run> runs;
	for (unsigned int i = (unsigned int)games.size(); i-- > 0;) {
		const std::string name = RunNameOf(games[i].name);
		Run* found = NULL;
		for (Run& run : runs) {
			if (run.name == name && run.difficulty == games[i].difficulty)
				found = &run;
		}
		if (!found) {
			runs.push_back({ name, games[i].difficulty, {} });
			found = &runs.back();
		}
		found->games.push_back(i);
	}

	std::vector<Row> rows;
	for (const Run& run : runs) {
		const std::string difficulty = DifficultyOf(run.difficulty);
		rows.push_back(Heading(difficulty.empty() ? GameLabel(run.name) :
			GameLabel(run.name) + " (" + difficulty + ")"));
		if (run.games.size() > 1) {
			const Row average = AverageRow(model, run);
			if (!average.cells[GameName].empty())
				rows.push_back(average);
		}
		for (unsigned int index : run.games)
			rows.push_back(GameRow(games[index], index + 1, now));
	}
	return rows;
}

std::vector<Row> Kills(const SessionModel& model, unsigned long long now) {
	using PlayEvents::TierChampion;
	std::vector<Row> rows;

	// Wherever something died, and wherever outside a town time was spent.
	std::vector<unsigned int> fought;
	for (const auto& area : model.Areas()) {
		if (area.second.kills.Total() > 0 || (!area.second.town && model.AreaMs(area.first, now) > 0))
			fought.push_back(area.first);
	}
	std::stable_sort(fought.begin(), fought.end(), [&model](unsigned int a, unsigned int b) {
		return model.Areas().at(a).kills.Total() > model.Areas().at(b).kills.Total();
	});
	if (!fought.empty())
		rows.push_back(Heading("Areas"));
	for (unsigned int id : fought) {
		const SessionModel::Area& area = model.Areas().at(id);
		Row row = { std::vector<std::string>(KillColumns), false, false };
		row.cells[KillName] = AreaLabel(model, id);
		row.cells[KillTotal] = Some(area.kills.Total());
		row.cells[KillChampions] = Some(area.kills.Champions());
		row.cells[KillUniques] = Some(area.kills.Uniques());
		row.cells[KillTime] = ShortClock(model.AreaMs(id, now));
		row.cells[KillDetail] = area.gained > 0 ? ShortAmount((long long)area.gained) + " xp" : "";
		rows.push_back(row);
	}

	std::vector<unsigned int> kinds;
	for (const auto& monster : model.Monsters())
		kinds.push_back(monster.first);
	std::stable_sort(kinds.begin(), kinds.end(), [&model](unsigned int a, unsigned int b) {
		return model.Monsters().at(a).kills.Total() > model.Monsters().at(b).kills.Total();
	});
	if (!kinds.empty())
		rows.push_back(Heading("Monsters"));
	for (unsigned int id : kinds) {
		const SessionModel::Monster& monster = model.Monsters().at(id);
		Row row = { std::vector<std::string>(KillColumns), false, false };
		row.cells[KillName] = monster.name.empty() ? "Monster " + std::to_string(id) : monster.name;
		row.cells[KillTotal] = Some(monster.kills.Total());
		row.cells[KillChampions] = Some(monster.kills.Champions());
		row.cells[KillUniques] = Some(monster.kills.Uniques());
		rows.push_back(row);
	}

	if (!model.Notables().empty())
		rows.push_back(Heading("Unique monsters"));
	for (size_t i = model.Notables().size(); i-- > 0;) {
		const SessionModel::NotableKill& kill = model.Notables()[i];
		Row row = { std::vector<std::string>(KillColumns), false, false };
		row.cells[KillName] = kill.name;
		row.cells[KillTime] = ShortClock(kill.at);
		row.cells[KillDetail] = AreaLabel(model, kill.area);
		rows.push_back(row);
	}
	return rows;
}

std::vector<Row> Drops(const SessionModel& model) {
	std::vector<Row> rows;
	for (size_t i = model.Drops().size(); i-- > 0;) {
		const SessionModel::Drop& drop = model.Drops()[i];
		Row row = { std::vector<std::string>(DropColumns), false, false };
		row.cells[DropTime] = ShortClock(drop.at);
		row.cells[DropItem] = drop.item.name;
		row.cells[DropArea] = drop.item.areaName.empty() ? AreaLabel(model, drop.item.area) :
			drop.item.areaName;
		row.cells[DropGame] = std::to_string(drop.game + 1);
		row.cells[DropPing] = std::to_string(drop.item.ping);
		row.colors.assign(DropColumns, -1);
		row.colors[DropItem] = (int)drop.item.color;
		rows.push_back(row);
	}
	return rows;
}

namespace {
	const char* const kSessionPrefix = "session:";

	Row SessionRow(const std::string& file, const std::string& started,
			const std::string& character, bool hardcore) {
		Row row = { std::vector<std::string>(SessionColumns), false, false };
		row.cells[SessionStarted] = started;
		row.cells[SessionCharacter] = character + (hardcore ? " (HC)" : "");
		row.key = SessionKey(file);
		return row;
	}
}

std::string SessionKey(const std::string& file) {
	return kSessionPrefix + file;
}

bool SessionOf(const std::string& key, std::string& file) {
	return KeyRest(key, kSessionPrefix, file);
}

std::vector<Row> Sessions(const std::vector<SessionIndex::Entry>& entries,
		const PlayEvents::Started* current, std::string (*started)(long long)) {
	std::vector<Row> rows;
	if (current)
		rows.push_back(SessionRow("", "This session", current->character, current->hardcore));
	if (!entries.empty())
		rows.push_back(Heading("Past sessions"));
	for (const SessionIndex::Entry& entry : entries) {
		// A damaged log has no header to say when or whose.
		const bool damaged = entry.startedAt <= 0 && entry.character.empty();
		rows.push_back(SessionRow(entry.file, damaged ? "Unreadable" : started(entry.startedAt),
			entry.character, entry.hardcore));
	}
	return rows;
}

std::vector<Row> SessionsMatching(const std::vector<Row>& sessions, const std::string& text) {
	if (text.empty())
		return sessions;

	std::vector<Row> kept, past;
	const Row* heading = NULL;
	for (const Row& row : sessions) {
		if (row.heading)
			heading = &row;
		else if (heading)
			past.push_back(row);
		else
			kept.push_back(row);
	}

	// Without their heading, whose own words would otherwise find all of them.
	const std::vector<Row> matching = Matching(past, text);
	if (!matching.empty())
		kept.push_back(*heading);
	kept.insert(kept.end(), matching.begin(), matching.end());
	return kept;
}

int RowOfSession(const std::vector<Row>& sessions, const std::string& file) {
	const std::string key = SessionKey(file);
	for (size_t i = 0; i < sessions.size(); i++) {
		if (sessions[i].key == key)
			return (int)i;
	}
	return -1;
}

bool OverLimit(const Saved& saved) {
	return saved.limit != SessionIndex::KeepAll && saved.limit != SessionIndex::KeepNone &&
		saved.count > saved.limit;
}

std::string SavedText(const Saved& saved) {
	// The next session's own log is one more.
	if (OverLimit(saved))
		return "Next session deletes " + Count(saved.count + 1 - saved.limit);
	return Count(saved.count) +
		(saved.limit == SessionIndex::KeepNone ? " saved, not saving more" : " saved");
}

std::vector<std::string> KeepNames() {
	std::vector<std::string> names;
	for (unsigned int choice : SessionIndex::KeepChoices())
		names.push_back(choice == SessionIndex::KeepNone ? "None" :
			choice == SessionIndex::KeepAll ? "Unlimited" : "Latest " + Count(choice));
	return names;
}

}
