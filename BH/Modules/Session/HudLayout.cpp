#include "HudLayout.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include "../Tracking/PlayFormat.h"

using namespace HudBlock;

namespace HudLayout {

namespace {
	const char* const kViews[ViewCount] = { "Line", "Compact", "Full" };

	// How far back the HUD's "recent" rate looks.
	const unsigned long long kRecentMs = 60 * 1000;

	// How many figures a row has in the compact view.
	const size_t kAcross = 2;

	const unsigned long long kSecondMs = 1000;
	const unsigned long long kMinuteMs = 60 * kSecondMs;
	const unsigned long long kHourMs = 60 * kMinuteMs;

	// Past these, how long or how many games is not worth putting a figure on.
	const long long kLongestMs = 100 * (long long)kHourMs;
	const long long kMostGames = 9999;

	const char* const kNone = "-";

	const char* const kSession = "This session";
	const char* const kGame = "This game";
	const char* const kExperience = "Experience";
	const char* const kKills = "Kills this session";
	const char* const kGameKills = "Kills this game";
	const char* const kLast = "Last game";
	const char* const kOther = "Clock and connection";

	double Per(double amount, unsigned long long ms, unsigned long long each) {
		return ms > 0 ? amount * (double)each / (double)ms : 0.0;
	}

	std::string KillsPer(unsigned int count, unsigned long long ms, unsigned long long each) {
		return PlayFormat::Often(Per(count, ms, each));
	}

	std::string Progress(const Figures& figures) {
		if (figures.progress < 0.0)
			return kNone;
		char text[16];
		snprintf(text, sizeof(text), "%.1f%%", figures.progress);
		return text;
	}

	std::string TimeOfDay(const Scene& scene) {
		if (scene.hour < 0)
			return kNone;
		char text[16];
		snprintf(text, sizeof(text), "%d:%.2d %s", scene.hour % 12 == 0 ? 12 : scene.hour % 12,
			scene.minute, scene.hour < 12 ? "AM" : "PM");
		return text;
	}

	struct Kind {
		const char* group;
		const char* word;		// in the config, and never changed once released
		const char* name;		// where it is picked, and in the full view
		const char* label;		// in the others
		const char* about;
		std::string (*value)(const Figures&);
		bool text = false;		// words of any length
	};

	using namespace PlayFormat;
	typedef const Figures& F;

	// In the order of the figures.
	const Kind kKinds[] = {
		{ kSession, "session", "Session time", "Session", "Time since the session started, lobby included",
			[](F f) { return ShortClock(f.sessionMs); } },
		{ kSession, "played", "Time played", "Played", "Time spent in games",
			[](F f) { return ShortClock(f.playedMs); } },
		{ kSession, "avggame", "Average game time", "Average game", "How long your finished games took",
			[](F f) { return f.finished ? ShortClock(f.averageMs) : kNone; } },
		{ kSession, "gameshour", "Games/h", "Games/h", "Finished games per hour, lobby included",
			[](F f) { return f.finished ? Often(f.gamesPerHour) : kNone; } },
		{ kSession, "deaths", "Deaths", "Deaths", "Times you died this session",
			[](F f) { return std::to_string(f.deaths); } },
		{ kSession, "drops", "Drops", "Drops", "Items your filter pinged",
			[](F f) { return Count(f.drops); } },
		{ kSession, "lastdrop", "Last drop", "Drop", "The last item your filter pinged",
			[](F f) { return f.lastDrop.empty() ? kNone : f.lastDrop; }, true },

		{ kGame, "game", "Game number", "Game", "How many games you have joined",
			[](F f) { return std::to_string(f.games); } },
		{ kGame, "gametime", "Game time", "Game time", "How long this game has run",
			[](F f) { return ShortClock(f.gameMs); } },
		{ kGame, "gamename", "Game name", "Name", "What this game is called",
			[](F f) { return f.inGame ? f.gameName : kNone; }, true },
		{ kGame, "players", "Players", "Players", "Players in this game",
			[](F f) { return f.players ? std::to_string(f.players) : kNone; } },
		{ kGame, "area", "Area", "Area", "The area you are in",
			[](F f) { return f.area.empty() ? kNone : f.area; }, true },
		{ kGame, "arealevel", "Area level", "Area level", "The level of the area's monsters",
			[](F f) { return f.scene.areaLevel ? std::to_string(f.scene.areaLevel) : kNone; } },

		{ kExperience, "xp", "Session XP rate", "Session XP", "Experience per second over the time played",
			[](F f) { return ShortRate(f.playedRate); } },
		{ kExperience, "recentxp", "Recent XP rate", "Recent", "Experience per second over the last minute",
			[](F f) { return ShortRate(f.recentRate); } },
		{ kExperience, "gamexp", "Game XP rate", "Game XP", "Experience per second in this game",
			[](F f) { return ShortRate(f.gameRate); } },
		{ kExperience, "gained", "XP gained", "Gained", "Experience this session, less what deaths took",
			[](F f) { return ShortAmount(f.gained); } },
		{ kExperience, "gamegained", "Game XP gained", "Game gained", "Experience this game, less what deaths took",
			[](F f) { return ShortAmount(f.gameGained); } },
		{ kExperience, "progress", "Level progress", "Level", "How far through the level you are", Progress },
		{ kExperience, "tolevel", "Time to level", "To level", "Time played to the next level, at the session's rate",
			[](F f) { return f.toLevelMs < 0 || f.toLevelMs > kLongestMs ? kNone :
				ShortClock((unsigned long long)f.toLevelMs); } },
		{ kExperience, "gamestolevel", "Games to level", "Games to level", "Games to the next level, at your average game",
			[](F f) { return f.gamesToLevel < 0 || f.gamesToLevel > kMostGames ? kNone : Count(f.gamesToLevel); } },
		{ kExperience, "levels", "Levels gained", "Levels", "Levels gained this session",
			[](F f) { return std::to_string(f.levels); } },

		{ kKills, "kills", "Kills", "Kills", "Monsters of every kind that died in view",
			[](F f) { return Count(f.kills.Total()); } },
		{ kKills, "killsmin", "Kills/m", "Kills/m", "Per minute over the time played",
			[](F f) { return KillsPer(f.kills.Total(), f.playedMs, kMinuteMs); } },
		{ kKills, "killssec", "Kills/s", "Kills/s", "Per second over the time played",
			[](F f) { return KillsPer(f.kills.Total(), f.playedMs, kSecondMs); } },
		{ kKills, "champions", "Champion kills", "Champions", "Champions that died in view",
			[](F f) { return Count(f.kills.Champions()); } },
		{ kKills, "championsmin", "Champions/m", "Champions/m", "Per minute over the time played",
			[](F f) { return KillsPer(f.kills.Champions(), f.playedMs, kMinuteMs); } },
		{ kKills, "championssec", "Champions/s", "Champions/s", "Per second over the time played",
			[](F f) { return KillsPer(f.kills.Champions(), f.playedMs, kSecondMs); } },
		{ kKills, "uniques", "Unique kills", "Uniques", "Uniques, super uniques and act bosses that died in view",
			[](F f) { return Count(f.kills.Uniques()); } },
		{ kKills, "uniquesmin", "Uniques/m", "Uniques/m", "Per minute over the time played",
			[](F f) { return KillsPer(f.kills.Uniques(), f.playedMs, kMinuteMs); } },
		{ kKills, "uniquessec", "Uniques/s", "Uniques/s", "Per second over the time played",
			[](F f) { return KillsPer(f.kills.Uniques(), f.playedMs, kSecondMs); } },

		{ kGameKills, "gamekills", "Game kills", "Game kills", "Monsters of every kind that died in view",
			[](F f) { return Count(f.gameKills.Total()); } },
		{ kGameKills, "gamekillsmin", "Game kills/m", "Game kills/m", "Per minute over this game",
			[](F f) { return KillsPer(f.gameKills.Total(), f.gameMs, kMinuteMs); } },
		{ kGameKills, "gamekillssec", "Game kills/s", "Game kills/s", "Per second over this game",
			[](F f) { return KillsPer(f.gameKills.Total(), f.gameMs, kSecondMs); } },
		{ kGameKills, "gamechampions", "Game champion kills", "Game champions", "Champions that died in view",
			[](F f) { return Count(f.gameKills.Champions()); } },
		{ kGameKills, "gamechampionsmin", "Game champions/m", "Game champions/m", "Per minute over this game",
			[](F f) { return KillsPer(f.gameKills.Champions(), f.gameMs, kMinuteMs); } },
		{ kGameKills, "gamechampionssec", "Game champions/s", "Game champions/s", "Per second over this game",
			[](F f) { return KillsPer(f.gameKills.Champions(), f.gameMs, kSecondMs); } },
		{ kGameKills, "gameuniques", "Game unique kills", "Game uniques", "Uniques, super uniques and act bosses that died in view",
			[](F f) { return Count(f.gameKills.Uniques()); } },
		{ kGameKills, "gameuniquesmin", "Game uniques/m", "Game uniques/m", "Per minute over this game",
			[](F f) { return KillsPer(f.gameKills.Uniques(), f.gameMs, kMinuteMs); } },
		{ kGameKills, "gameuniquessec", "Game uniques/s", "Game uniques/s", "Per second over this game",
			[](F f) { return KillsPer(f.gameKills.Uniques(), f.gameMs, kSecondMs); } },

		{ kLast, "lasttime", "Last game time", "Last game", "How long the game before this one took",
			[](F f) { return f.finished ? ShortClock(f.last.ms) : kNone; } },
		{ kLast, "lastgained", "Last game XP gained", "Last gained", "Experience in it, less what deaths took",
			[](F f) { return f.finished ? ShortAmount(f.last.gained) : kNone; } },
		{ kLast, "lastxp", "Last game XP rate", "Last XP", "Experience per second in it",
			[](F f) { return f.finished ? ShortRate(Per((double)f.last.gained, f.last.ms, kSecondMs)) : kNone; } },
		{ kLast, "lastkills", "Last game kills", "Last kills", "Monsters of every kind that died in view",
			[](F f) { return f.finished ? Count(f.last.kills.Total()) : kNone; } },
		{ kLast, "lastchampions", "Last game champion kills", "Last champions", "Champions that died in view",
			[](F f) { return f.finished ? Count(f.last.kills.Champions()) : kNone; } },
		{ kLast, "lastuniques", "Last game unique kills", "Last uniques", "Uniques, super uniques and act bosses that died in view",
			[](F f) { return f.finished ? Count(f.last.kills.Uniques()) : kNone; } },

		{ kOther, "clock", "Time of day", "Time", "The time on your computer's clock",
			[](F f) { return TimeOfDay(f.scene); } },
		{ kOther, "ping", "Ping", "Ping", "Milliseconds to the game server and back",
			[](F f) { return f.scene.ping < 0 ? kNone : std::to_string(f.scene.ping); } },
	};
	static_assert(sizeof(kKinds) / sizeof(kKinds[0]) == FigureCount, "a kind for every figure");

	std::string Lower(std::string text) {
		for (char& c : text)
			c = (char)std::tolower((unsigned char)c);
		return text;
	}

	bool Has(const Choice& choice, Figure figure) {
		return std::find(choice.begin(), choice.end(), figure) != choice.end();
	}

	std::string LabelOf(Figure figure, const Figures& figures, View view) {
		if (figure == FigureProgress)
			return "Level " + std::to_string(figures.level);
		if (view == ViewFull)
			return kKinds[figure].name;
		// A line has room for one rate, which is the session's unless it says otherwise.
		return view == ViewLine && figure == FigureSessionRate ? "XP" : kKinds[figure].label;
	}

	bool IsShown(Figure figure, const Figures& figures) {
		return figure != FigureLastDrop || !figures.lastDrop.empty();
	}

	// Two clocks go without a name: the session's where it opens the line, and the
	// game's straight after the game's number.
	std::vector<Section> Line(const Choice& choice, const Figures& figures) {
		Row row;
		Figure before = FigureCount;
		for (Figure figure : choice) {
			if (!IsShown(figure, figures))
				continue;
			if (!(figure == FigureSessionTime && before == FigureCount) &&
					!(figure == FigureGameTime && before == FigureGameNumber))
				row.push_back(Label(LabelOf(figure, figures, ViewLine)));
			row.push_back(Value(ValueOf(figure, figures)));
			before = figure;
		}
		if (row.empty())
			return {};
		return { { row } };
	}

	unsigned long long LengthOf(const SessionModel::Game& game) {
		return game.leftAt > game.joinedAt ? game.leftAt - game.joinedAt : 0;
	}

	long long NetOf(const SessionModel::Game& game) {
		return (long long)game.gained - (long long)game.lost;
	}
}

const char* NameOf(View view) {
	return view < ViewCount ? kViews[view] : "";
}

View ViewNamed(const std::string& name) {
	const std::string wanted = Lower(name);
	for (int view = 0; view < ViewCount; view++) {
		if (wanted == Lower(kViews[view]))
			return (View)view;
	}
	return ViewCount;
}

View Next(View view, int step) {
	const int count = ViewCount;
	return (View)((((int)view + step) % count + count) % count);
}

const char* NameOf(Figure figure) {
	return figure < FigureCount ? kKinds[figure].name : "";
}

const char* AboutOf(Figure figure) {
	return figure < FigureCount ? kKinds[figure].about : "";
}

const char* GroupOf(Figure figure) {
	return figure < FigureCount ? kKinds[figure].group : "";
}

Choice DefaultOf(View view) {
	switch (view) {
		case ViewCompact:
			return { FigureSessionTime, FigurePlayed, FigureGameNumber, FigureGameTime,
				FigureSessionRate, FigureRecentRate };
		case ViewFull:
			return { FigureSessionTime, FigureGameNumber, FigureGameTime, FigureSessionRate,
				FigureGameRate, FigureProgress, FigureToLevel, FigureKills, FigureKillsPerMinute,
				FigureChampions, FigureUniques, FigureDeaths, FigureLastDrop };
		default:
			return { FigureSessionTime, FigureGameNumber, FigureGameTime, FigureSessionRate };
	}
}

std::string Write(const Choice& choice) {
	std::string text;
	for (Figure figure : choice)
		text += std::string(text.empty() ? "" : ", ") + kKinds[figure].word;
	return text;
}

Choice Read(const std::string& text, View view) {
	Choice choice;
	std::string word;
	for (size_t i = 0; i <= text.size(); i++) {
		if (i < text.size() && text[i] != ',') {
			if (!std::isspace((unsigned char)text[i]))
				word += (char)std::tolower((unsigned char)text[i]);
			continue;
		}
		for (int figure = 0; figure < FigureCount; figure++) {
			if (word == kKinds[figure].word && !Has(choice, (Figure)figure))
				choice.push_back((Figure)figure);
		}
		word.clear();
	}
	return choice.empty() ? DefaultOf(view) : choice;
}

Choice Others(const Choice& choice) {
	Choice others;
	for (int figure = 0; figure < FigureCount; figure++) {
		if (!Has(choice, (Figure)figure))
			others.push_back((Figure)figure);
	}
	return others;
}

void Put(Choice& choice, Figure figure, int at) {
	choice.erase(std::remove(choice.begin(), choice.end(), figure), choice.end());
	const int place = (std::max)(0, (std::min)(at, (int)choice.size()));
	choice.insert(choice.begin() + place, figure);
}

bool Remove(Choice& choice, Figure figure) {
	if (!Has(choice, figure) || choice.size() == 1)
		return false;
	choice.erase(std::remove(choice.begin(), choice.end(), figure), choice.end());
	return true;
}

Figures FiguresOf(const SessionModel& model, unsigned long long now,
		const SessionRows::Level& level, const Scene& scene) {
	const std::vector<SessionModel::Game>& games = model.Games();
	Figures figures = {};
	figures.sessionMs = now;
	figures.playedMs = model.PlayedMs(now);
	figures.gameMs = model.GameMs(now);
	figures.games = (unsigned int)games.size();

	// Every game but the one being played.
	figures.finished = figures.games - (model.InGame() ? 1 : 0);
	long long finishedGained = 0;
	if (figures.finished > 0) {
		unsigned long long finishedMs = 0;
		for (unsigned int i = 0; i < figures.finished; i++) {
			finishedMs += LengthOf(games[i]);
			finishedGained += NetOf(games[i]);
		}
		const SessionModel::Game& last = games[figures.finished - 1];
		figures.averageMs = finishedMs / figures.finished;
		figures.gamesPerHour = Per(figures.finished, last.leftAt, kHourMs);
		figures.last = { LengthOf(last), NetOf(last), last.kills };
	}

	figures.inGame = model.InGame();
	if (figures.inGame) {
		const SessionModel::Game& game = games.back();
		figures.gameName = game.name.empty() ? "Single player" : game.name;
		figures.players = game.playersNow;
		figures.gameGained = NetOf(game);
		figures.gameKills = game.kills;
	}
	if (model.CurrentArea())
		figures.area = model.CurrentArea()->name;

	figures.gameRate = model.GameRate(now);
	figures.playedRate = model.PlayedRate(now);
	figures.recentRate = model.RecentRate(now, kRecentMs);
	figures.gained = (long long)model.Gained() - (long long)model.Lost();
	figures.level = model.Level();
	figures.progress = -1.0;
	figures.toLevelMs = -1;
	figures.gamesToLevel = -1;
	if (!games.empty() && level.to > level.from) {
		const unsigned long long experience = games.back().experience;
		if (experience >= level.from && experience <= level.to) {
			const unsigned long long rest = level.to - experience;
			figures.progress = (double)(experience - level.from) * 100.0 /
				(double)(level.to - level.from);
			if (figures.playedRate > 0.0)
				figures.toLevelMs = (long long)((double)rest / figures.playedRate * 1000.0);
			if (finishedGained > 0)
				figures.gamesToLevel = (long long)std::ceil((double)rest *
					(double)figures.finished / (double)finishedGained);
		}
	}
	figures.levels = model.LevelsGained();
	figures.kills = model.KillTotals();
	figures.deaths = model.Deaths();
	figures.drops = (unsigned int)model.Drops().size();
	if (!model.Drops().empty())
		figures.lastDrop = model.Drops().back().item.name;
	figures.scene = scene;
	return figures;
}

Figures Sample() {
	const auto killed = [](unsigned int normal, unsigned int champions, unsigned int uniques) {
		SessionModel::KillCounts kills;
		kills.byTier[PlayEvents::TierNormal] = normal;
		kills.byTier[PlayEvents::TierChampion] = champions;
		kills.byTier[PlayEvents::TierUnique] = uniques;
		return kills;
	};

	Figures figures = {};
	figures.sessionMs = 72 * kMinuteMs + 34 * kSecondMs;
	figures.playedMs = 58 * kMinuteMs + 10 * kSecondMs;
	figures.gameMs = 3 * kMinuteMs + 21 * kSecondMs;
	figures.games = 7;
	figures.finished = 6;
	figures.averageMs = 9 * kMinuteMs + 8 * kSecondMs;
	figures.gamesPerHour = 5.2;
	figures.inGame = true;
	figures.gameName = "baal-7";
	figures.players = 8;
	figures.area = "Throne of Destruction";
	figures.gameRate = 61500;
	figures.playedRate = 51900;
	figures.recentRate = 73500;
	figures.gained = 181131000;
	figures.gameGained = 12361500;
	figures.level = 86;
	figures.progress = 42.3;
	figures.toLevelMs = (long long)(95 * kMinuteMs);
	figures.gamesToLevel = 11;
	figures.levels = 2;
	figures.kills = killed(1675, 22, 16);
	figures.gameKills = killed(104, 3, 2);
	figures.deaths = 1;
	figures.drops = 9;
	figures.lastDrop = "Ist Rune";
	figures.last = { 8 * kMinuteMs + 47 * kSecondMs, 27350000, killed(268, 4, 3) };
	figures.scene.areaLevel = 85;
	figures.scene.ping = 48;
	figures.scene.hour = 21;
	figures.scene.minute = 26;
	return figures;
}

std::string ValueOf(Figure figure, const Figures& figures) {
	return figure < FigureCount ? kKinds[figure].value(figures) : "";
}

std::vector<Section> Sections(View view, const Choice& choice, const Figures& figures) {
	if (view == ViewLine)
		return Line(choice, figures);

	const size_t across = view == ViewCompact ? kAcross : 1;
	Section rows;
	bool open = false;	// the last row takes another figure
	for (Figure figure : choice) {
		if (!IsShown(figure, figures))
			continue;
		const std::string label = LabelOf(figure, figures, view);
		if (kKinds[figure].text && across > 1) {
			rows.push_back({ Label(label), Cell{ ValueOf(figure, figures), ToneValue, true, true } });
			open = false;
			continue;
		}
		if (!open)
			rows.push_back(Row());
		rows.back().push_back(Label(label));
		rows.back().push_back(Value(ValueOf(figure, figures)));
		open = rows.back().size() < 2 * across;
	}
	if (rows.empty())
		return {};
	return { rows };
}

}
