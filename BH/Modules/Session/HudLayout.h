#pragma once
#include <string>
#include <vector>
#include "../Tracking/HudBlock.h"
#include "SessionModel.h"
#include "SessionRows.h"

// What the session HUD says, worked out without the game: the figures there are
// to show, which of them each view shows and in what order, and the rows they
// come to.
namespace HudLayout {

// The views, from least to most. The order is the order a setting counts them
// in and the order they are stepped through.
enum View {
	ViewLine,		// its figures on one line
	ViewCompact,	// two figures to a row, named as shortly as they can be
	ViewFull,		// one to a row, named in full
	ViewCount
};

// What the views are called, as a setting lists them and a command names them.
const char* NameOf(View view);

// The view a name means, whatever case it is typed in, or ViewCount for none.
View ViewNamed(const std::string& name);

View Next(View view, int step);

// What a view can show, in the order they are offered, group by group.
enum Figure {
	FigureSessionTime,
	FigurePlayed,
	FigureAverageGame,
	FigureGamesPerHour,
	FigureDeaths,
	FigureDrops,
	FigureLastDrop,

	FigureGameNumber,
	FigureGameTime,
	FigureGameName,
	FigurePlayers,
	FigureArea,
	FigureAreaLevel,

	FigureSessionRate,
	FigureRecentRate,
	FigureGameRate,
	FigureGained,
	FigureGameGained,
	FigureProgress,
	FigureToLevel,
	FigureGamesToLevel,
	FigureLevels,

	FigureKills,
	FigureKillsPerMinute,
	FigureKillsPerSecond,
	FigureChampions,
	FigureChampionsPerMinute,
	FigureChampionsPerSecond,
	FigureUniques,
	FigureUniquesPerMinute,
	FigureUniquesPerSecond,

	FigureGameKills,
	FigureGameKillsPerMinute,
	FigureGameKillsPerSecond,
	FigureGameChampions,
	FigureGameChampionsPerMinute,
	FigureGameChampionsPerSecond,
	FigureGameUniques,
	FigureGameUniquesPerMinute,
	FigureGameUniquesPerSecond,

	FigureLastTime,
	FigureLastGained,
	FigureLastRate,
	FigureLastKills,
	FigureLastChampions,
	FigureLastUniques,

	FigureTimeOfDay,
	FigurePing,

	FigureCount
};

// What a figure is called where it is picked, what it is, and what it is offered
// under.
const char* NameOf(Figure figure);
const char* AboutOf(Figure figure);
const char* GroupOf(Figure figure);

// The figures a view shows, in order. None is in it twice, and it always has one:
// a HUD with nothing on it could not be found to be placed.
typedef std::vector<Figure> Choice;

// What a view shows until it is changed.
Choice DefaultOf(View view);

// A choice as the config keeps it, "session, game, xp", and back. A word that
// names no figure, or one already named, is passed over, and a list that names
// none is the view's default.
std::string Write(const Choice& choice);
Choice Read(const std::string& text, View view);

// The figures that are not in a choice, in the order they are offered.
Choice Others(const Choice& choice);

// Puts a figure at a place, counted as it is once the figure is there: one that
// is new to the choice, or one that is in it already and moves. Past the end is
// at the end.
void Put(Choice& choice, Figure figure, int at);

// False, having changed nothing, where the figure is not in the choice or is the
// only one there is.
bool Remove(Choice& choice, Figure figure);

// What the HUD can say that is no part of the session: the game and the clock on
// the wall as they are now.
struct Scene {
	unsigned int areaLevel = 0;		// or 0 where the area has none, as a town has not
	int ping = -1;					// in milliseconds, or below 0 where it is not known
	int hour = -1;					// of 24, or below 0 where it is not known
	int minute = 0;
};

// A game that is over.
struct Finished {
	unsigned long long ms;
	long long gained;				// net of what deaths took
	SessionModel::KillCounts kills;
};

// A session's figures at a moment on its clock.
struct Figures {
	unsigned long long sessionMs;
	unsigned long long playedMs;
	unsigned long long gameMs;
	unsigned int games;
	unsigned int finished;			// of the games, how many are over
	unsigned long long averageMs;	// of those
	double gamesPerHour;			// and how many of those an hour, lobby included

	bool inGame;
	std::string gameName;
	unsigned int players;
	std::string area;

	double gameRate;
	double playedRate;
	double recentRate;
	long long gained;				// net of what deaths took
	long long gameGained;
	unsigned int level;
	double progress;				// percent through the level, or below 0 where it has no end
	long long toLevelMs;			// at the session's rate, or -1 where it is not getting there
	long long gamesToLevel;			// at the average game's gain, or -1 likewise
	unsigned int levels;

	SessionModel::KillCounts kills;
	SessionModel::KillCounts gameKills;
	unsigned int deaths;
	unsigned int drops;
	std::string lastDrop;

	Finished last;					// the last game that is over, where one is
	Scene scene;
};

Figures FiguresOf(const SessionModel& model, unsigned long long now,
	const SessionRows::Level& level, const Scene& scene = Scene());

// A session that could have been, for showing a view with none going.
Figures Sample();

// A figure as it is written, without its name: "3:21".
std::string ValueOf(Figure figure, const Figures& figures);

// The rows of a view. Text of any length, as a drop's name is, has a row to itself
// in the compact view, where it would push the figures beside it about. A last drop is left out until there has been one.
std::vector<HudBlock::Section> Sections(View view, const Choice& choice, const Figures& figures);

}
