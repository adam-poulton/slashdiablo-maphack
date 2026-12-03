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
	ViewCompact,	// two figures to a row
	ViewFull,		// the same, with room for more of them
	ViewCount
};

// What the views are called, as a setting lists them and a command names them.
const char* NameOf(View view);

// The view a name means, whatever case it is typed in, or ViewCount for none.
View ViewNamed(const std::string& name);

View Next(View view, int step);

// What a view can show, in the order they are offered.
enum Figure {
	FigureSessionTime,
	FigurePlayed,
	FigureGame,
	FigureGameRate,
	FigureSessionRate,
	FigureRecentRate,
	FigureGained,
	FigureProgress,
	FigureToLevel,
	FigureLevels,
	FigureKills,
	FigureUniques,
	FigureDeaths,
	FigureDrops,
	FigureLastDrop,
	FigureCount
};

// What a figure is called where it is picked, and what it is.
const char* NameOf(Figure figure);
const char* AboutOf(Figure figure);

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

// A session's figures at a moment on its clock.
struct Figures {
	unsigned long long sessionMs;
	unsigned long long playedMs;
	unsigned long long gameMs;
	unsigned int games;
	double gameRate;
	double playedRate;
	double recentRate;
	long long gained;		// net of what deaths took
	unsigned int level;
	double progress;		// percent through the level, or below 0 where it has no end
	long long toLevelMs;	// at the session's rate, or -1 where it is not getting there
	unsigned int levels;
	unsigned int kills;
	unsigned int uniques;
	unsigned int deaths;
	unsigned int drops;
	std::string lastDrop;
};

Figures FiguresOf(const SessionModel& model, unsigned long long now,
	const SessionRows::Level& level);

// A session that could have been, for showing a view with none going.
Figures Sample();

// A figure as it is written, without its name: "3:21".
std::string ValueOf(Figure figure, const Figures& figures);

// The rows of a view. A last drop stands on a row of its own outside the line
// view, its name being of any length, and is left out until there has been one.
std::vector<HudBlock::Section> Sections(View view, const Choice& choice, const Figures& figures);

}
