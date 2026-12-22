#pragma once
#include <string>
#include <vector>
#include "../Tracking/ListRows.h"
#include "SessionHistory.h"
#include "SessionModel.h"

// What the session window lists, as rows of text worked out without the game:
// the sessions there are to pick from, and what each tab lists of the one
// picked. The window lays them out and draws them.
namespace SessionRows {

using ListRows::Row;
using ListRows::KeyRest;
using ListRows::Matching;

// Whose a session is, with the level and class once a game has been joined:
// "Sorc_One, level 81 Sorceress".
std::string Who(const SessionModel& model);

// What the overview is told that a session's events do not hold.
struct Level {
	unsigned long long from;	// experience the character's level starts at
	unsigned long long to;		// and the next one, or 0 where there is none
};

// The overview in its two parts, read side by side or one after the other. Each
// is a name and a figure to a row, under headings.
struct OverviewRows {
	std::vector<Row> play;			// the session, and the game being played while there is one
	std::vector<Row> experience;
};

OverviewRows Overview(const SessionModel& model, unsigned long long now, const Level& level);

// The columns of Games(), left to right.
enum GameColumn {
	GameNumber,
	GameName,
	GameLength,
	GameExperience,
	GameRate,
	GameLevel,
	GameColumns
};

// A row to a game under a heading for each kind of run, the run played most
// lately first and its games latest first. A run with two finished games or
// more opens with what they average.
std::vector<Row> Games(const SessionModel& model, unsigned long long now);

// The columns of Kills(), left to right.
enum KillColumn {
	KillName,
	KillTotal,
	KillChampions,
	KillUniques,
	KillTime,
	KillDetail,
	KillColumns
};

// Three headings. The areas fought in, with what died there, how long was
// spent and the experience earned, most kills first. The kinds of monster,
// most killed first. And each unique monster, super unique and act boss, latest
// first, with when it died and where.
std::vector<Row> Kills(const SessionModel& model, unsigned long long now);

// The columns of Drops(), left to right.
enum DropColumn {
	DropTime,
	DropItem,
	DropArea,
	DropGame,
	DropPing,
	DropColumns
};

// A row to each drop the item filter pinged, latest first, the item in the
// colour it was announced in.
std::vector<Row> Drops(const SessionModel& model);

// The columns of Sessions(), left to right.
enum SessionColumn {
	SessionStarted,
	SessionCharacter,
	SessionColumns
};

// The key of a session's row, and the log a key is of: "" for the session being
// played. False for a key that is no session's.
std::string SessionKey(const std::string& file);
bool SessionOf(const std::string& key, std::string& file);

// The sessions to pick from: the one being played, whose header is given where
// there is one, and under a heading every session there is a log of, as the
// index has them. A row says when its session began, as `started` writes a
// moment, and whose it was.
std::vector<Row> Sessions(const std::vector<SessionIndex::Entry>& entries,
	const PlayEvents::Started* current, std::string (*started)(long long));

// Those rows with only the past sessions that have the text in when they began
// or whose they were, whatever its case. The session being played stays, and
// the heading goes where nothing is left under it.
std::vector<Row> SessionsMatching(const std::vector<Row>& sessions, const std::string& text);

// Where a session's row is among those, by its log, or -1.
int RowOfSession(const std::vector<Row>& sessions, const std::string& file);

// The logs there are, and how many of them are kept before the oldest goes.
struct Saved {
	unsigned int count;			// that of the session being played among them
	unsigned int limit;			// one of SessionIndex::KeepChoices()
};

// Whether there are more than are kept, as after the limit is lowered. They are
// there until the next session is started.
bool OverLimit(const Saved& saved);

// "38 saved", or how many the next session deletes where there are too many. Where
// none are kept it says that the session being played is not one of them.
std::string SavedText(const Saved& saved);

// The limits to choose from, as SessionIndex::KeepChoices() has them: "None",
// "Latest 200", and "Unlimited".
std::vector<std::string> KeepNames();

// What kind of run a game is, by its name: the name without the number it ends
// in or whatever sets that number off, so that "baal-12", "baal-13" and "baal7"
// are all "baal". A name that is only a number is its own.
std::string RunNameOf(const std::string& game);

}
