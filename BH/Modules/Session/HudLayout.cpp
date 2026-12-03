#include "HudLayout.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include "../Tracking/PlayFormat.h"

using namespace HudBlock;

namespace HudLayout {

namespace {
	const char* const kViews[ViewCount] = { "Line", "Compact", "Full" };

	// How far back the HUD's "recent" rate looks.
	const unsigned long long kRecentMs = 60 * 1000;

	// How many figures a row has outside the line view.
	const size_t kAcross = 2;

	const char* const kNone = "-";

	struct Kind {
		const char* word;		// in the config, and never changed once released
		const char* name;		// where it is picked
		const char* about;
		const char* label;		// on the HUD
		const char* lineLabel;	// on the HUD's line, where it is another
	};

	// The game's label is its number, which is the session's to say.
	const Kind kKinds[FigureCount] = {
		{ "session", "Session time", "Time since the session started, lobby included", "Session", NULL },
		{ "played", "Time played", "Time spent in games", "Played", NULL },
		{ "game", "Game", "The game's number and how long it has run", "", NULL },
		{ "gamexp", "Game XP rate", "Experience per second in this game", "Game XP", NULL },
		{ "xp", "Session XP rate", "Experience per second over the time played", "Session XP", "XP" },
		{ "recentxp", "Recent XP rate", "Experience per second over the last minute", "Recent", NULL },
		{ "gained", "XP gained", "Experience gained, less what deaths took", "Gained", NULL },
		{ "progress", "Level progress", "How far through the level you are", "", NULL },
		{ "tolevel", "Time to level", "How long the rest of the level takes at the session's rate", "To level", NULL },
		{ "levels", "Levels gained", "Levels gained this session", "Levels", NULL },
		{ "kills", "Kills", "Monsters that died in view", "Kills", NULL },
		{ "uniques", "Unique kills", "Uniques, super uniques and act bosses that died in view", "Uniques", NULL },
		{ "deaths", "Deaths", "Times you died this session", "Deaths", NULL },
		{ "drops", "Drops", "Items your filter pinged", "Drops", NULL },
		{ "lastdrop", "Last drop", "The last item your filter pinged", "Drop", NULL },
	};

	std::string Lower(std::string text) {
		for (char& c : text)
			c = (char)std::tolower((unsigned char)c);
		return text;
	}

	bool Has(const Choice& choice, Figure figure) {
		return std::find(choice.begin(), choice.end(), figure) != choice.end();
	}

	std::string LabelOf(Figure figure, const Figures& figures, bool line) {
		if (figure == FigureGame)
			return "Game " + std::to_string(figures.games);
		if (figure == FigureProgress)
			return "Level " + std::to_string(figures.level);
		const Kind& kind = kKinds[figure];
		return line && kind.lineLabel ? kind.lineLabel : kind.label;
	}

	bool IsShown(Figure figure, const Figures& figures) {
		return figure != FigureLastDrop || !figures.lastDrop.empty();
	}

	std::vector<Section> Line(const Choice& choice, const Figures& figures) {
		Row row;
		for (Figure figure : choice) {
			if (!IsShown(figure, figures))
				continue;
			// A clock that opens the line is the session's without saying so.
			if (!row.empty() || figure != FigureSessionTime)
				row.push_back(Label(LabelOf(figure, figures, true)));
			row.push_back(Value(ValueOf(figure, figures)));
		}
		if (row.empty())
			return {};
		return { { row } };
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

Choice DefaultOf(View view) {
	if (view == ViewLine)
		return { FigureSessionTime, FigureGame, FigureSessionRate };
	Choice choice = { FigureSessionTime, FigurePlayed, FigureGame, FigureGameRate,
		FigureSessionRate, FigureRecentRate };
	if (view == ViewFull)
		choice.insert(choice.end(), { FigureKills, FigureDeaths, FigureLastDrop });
	return choice;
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
		const SessionRows::Level& level) {
	Figures figures;
	figures.sessionMs = now;
	figures.playedMs = model.PlayedMs(now);
	figures.gameMs = model.GameMs(now);
	figures.games = (unsigned int)model.Games().size();
	figures.gameRate = model.GameRate(now);
	figures.playedRate = model.PlayedRate(now);
	figures.recentRate = model.RecentRate(now, kRecentMs);
	figures.gained = (long long)model.Gained() - (long long)model.Lost();
	figures.level = model.Level();
	figures.progress = -1.0;
	figures.toLevelMs = -1;
	if (!model.Games().empty() && level.to > level.from) {
		const unsigned long long experience = model.Games().back().experience;
		if (experience >= level.from && experience <= level.to) {
			figures.progress = (double)(experience - level.from) * 100.0 /
				(double)(level.to - level.from);
			if (figures.playedRate > 0.0)
				figures.toLevelMs = (long long)((double)(level.to - experience) /
					figures.playedRate * 1000.0);
		}
	}
	figures.levels = model.LevelsGained();
	figures.kills = model.KillTotals().Total();
	figures.uniques = model.KillTotals().Uniques();
	figures.deaths = model.Deaths();
	figures.drops = (unsigned int)model.Drops().size();
	if (!model.Drops().empty())
		figures.lastDrop = model.Drops().back().item.name;
	return figures;
}

Figures Sample() {
	const unsigned long long second = 1000;
	const unsigned long long minute = 60 * second;
	Figures figures;
	figures.sessionMs = 72 * minute + 34 * second;
	figures.playedMs = 58 * minute + 10 * second;
	figures.gameMs = 3 * minute + 21 * second;
	figures.games = 7;
	figures.gameRate = 61500;
	figures.playedRate = 51900;
	figures.recentRate = 73500;
	figures.gained = 181131000;
	figures.level = 86;
	figures.progress = 42.3;
	figures.toLevelMs = (long long)(95 * minute);
	figures.levels = 2;
	figures.kills = 1713;
	figures.uniques = 16;
	figures.deaths = 1;
	figures.drops = 9;
	figures.lastDrop = "Ist Rune";
	return figures;
}

std::string ValueOf(Figure figure, const Figures& figures) {
	using namespace PlayFormat;
	switch (figure) {
		case FigureSessionTime:	return ShortClock(figures.sessionMs);
		case FigurePlayed:		return ShortClock(figures.playedMs);
		case FigureGame:		return ShortClock(figures.gameMs);
		case FigureGameRate:	return ShortRate(figures.gameRate);
		case FigureSessionRate:	return ShortRate(figures.playedRate);
		case FigureRecentRate:	return ShortRate(figures.recentRate);
		case FigureGained:		return ShortAmount(figures.gained);
		case FigureProgress: {
			if (figures.progress < 0.0)
				return kNone;
			char text[16];
			snprintf(text, sizeof(text), "%.1f%%", figures.progress);
			return text;
		}
		case FigureToLevel:
			// Past a hundred hours is not a wait worth putting a figure on.
			return figures.toLevelMs < 0 || figures.toLevelMs > 360000000LL ? kNone :
				ShortClock((unsigned long long)figures.toLevelMs);
		case FigureLevels:		return std::to_string(figures.levels);
		case FigureKills:		return Count(figures.kills);
		case FigureUniques:		return Count(figures.uniques);
		case FigureDeaths:		return std::to_string(figures.deaths);
		case FigureDrops:		return Count(figures.drops);
		case FigureLastDrop:	return figures.lastDrop.empty() ? kNone : figures.lastDrop;
		default:				return "";
	}
}

std::vector<Section> Sections(View view, const Choice& choice, const Figures& figures) {
	if (view == ViewLine)
		return Line(choice, figures);

	Section rows;
	bool open = false;	// the last row takes another figure
	for (Figure figure : choice) {
		if (!IsShown(figure, figures))
			continue;
		const std::string label = LabelOf(figure, figures, false);
		if (figure == FigureLastDrop) {
			rows.push_back({ Label(label), Cell{ ValueOf(figure, figures), ToneValue, true, true } });
			open = false;
			continue;
		}
		if (!open)
			rows.push_back(Row());
		rows.back().push_back(Label(label));
		rows.back().push_back(Value(ValueOf(figure, figures)));
		open = rows.back().size() < 2 * kAcross;
	}
	if (rows.empty())
		return {};
	return { rows };
}

}
