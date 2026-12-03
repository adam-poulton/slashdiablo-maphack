#include "doctest.h"
#include <string>
#include <vector>
#include "Modules/Session/HudLayout.h"

/*
 * The session HUD without the game: the figures chosen for its views, and what
 * each view says of them.
 */

using namespace HudBlock;
using namespace HudLayout;
using namespace PlayEvents;

namespace {

const unsigned long long kSecond = 1000;

Figures SomeFigures() {
	Figures figures = {};
	figures.sessionMs = (3600 + 12 * 60 + 34) * kSecond;
	figures.playedMs = (58 * 60 + 10) * kSecond;
	figures.gameMs = (3 * 60 + 21) * kSecond;
	figures.games = 7;
	figures.gameRate = 1250000;
	figures.playedRate = 980400;
	figures.recentRate = 1400000;
	return figures;
}

std::string Text(const Row& row) {
	std::string text;
	for (const Cell& cell : row)
		text += (text.empty() ? "" : " ") + cell.text;
	return text;
}

// A view as it is until it is changed.
std::vector<Section> Shown(View view, const Figures& figures) {
	return Sections(view, DefaultOf(view), figures);
}

}

TEST_CASE("the views are named, and a name finds its view whatever its case") {
	CHECK(std::string(NameOf(ViewLine)) == "Line");
	CHECK(std::string(NameOf(ViewCompact)) == "Compact");
	CHECK(ViewNamed("line") == ViewLine);
	CHECK(ViewNamed("COMPACT") == ViewCompact);
	CHECK(ViewNamed("Full") == ViewFull);
	CHECK(ViewNamed("everything") == ViewCount);
	CHECK(ViewNamed("") == ViewCount);
}

TEST_CASE("the session HUD has no view of a run, which is the race HUD's to show") {
	CHECK(ViewNamed("splits") == ViewCount);
}

TEST_CASE("stepping through the views goes round, either way") {
	CHECK(Next(ViewLine, 1) == ViewCompact);
	CHECK(Next(ViewCompact, 1) == ViewFull);
	CHECK(Next(ViewFull, 1) == ViewLine);
	CHECK(Next(ViewLine, -1) == ViewFull);
	CHECK(Next(ViewCompact, -4) == ViewLine);
}

TEST_CASE("the line view is the session clock, the game and its clock, and the rate") {
	const std::vector<Section> sections = Shown(ViewLine, SomeFigures());
	REQUIRE(sections.size() == 1);
	REQUIRE(sections[0].size() == 1);
	CHECK(Text(sections[0][0]) == "1:12:34 Game 7 3:21 XP +980.4K/s");
}

TEST_CASE("the session clock is named on the line where it does not open it") {
	const Choice choice = { FigurePlayed, FigureSessionTime };
	CHECK(Text(Sections(ViewLine, choice, SomeFigures())[0][0]) == "Played 58:10 Session 1:12:34");
}

TEST_CASE("the compact view is three rows of names and figures") {
	const std::vector<Section> sections = Shown(ViewCompact, SomeFigures());
	REQUIRE(sections.size() == 1);
	const Section& rows = sections[0];
	REQUIRE(rows.size() == 3);
	CHECK(Text(rows[0]) == "Session 1:12:34 Played 58:10");
	CHECK(Text(rows[1]) == "Game 7 3:21 Game XP +1.25M/s");
	CHECK(Text(rows[2]) == "Session XP +980.4K/s Recent +1.40M/s");
}

TEST_CASE("a name is told from a figure") {
	for (const Row& row : Shown(ViewCompact, SomeFigures())[0]) {
		REQUIRE(row.size() == 4);
		CHECK(row[0].tone == ToneLabel);
		CHECK(row[1].tone == ToneValue);
		CHECK(row[2].tone == ToneLabel);
		CHECK(row[3].tone == ToneValue);
	}
}

TEST_CASE("the full view is the compact one, and what has died and dropped") {
	Figures figures = SomeFigures();
	figures.kills = 1713;
	figures.deaths = 1;
	figures.lastDrop = "Ist Rune";

	const std::vector<Section> sections = Shown(ViewFull, figures);
	REQUIRE(sections.size() == 1);
	REQUIRE(sections[0].size() == 5);
	CHECK(Text(sections[0][0]) == "Session 1:12:34 Played 58:10");
	CHECK(Text(sections[0][3]) == "Kills 1,713 Deaths 1");
	CHECK(Text(sections[0][4]) == "Drop Ist Rune");
	// A drop's name stands against the left, as a name does, and however long it
	// is the figures over it stay where they were.
	CHECK(sections[0][4][1].left);
	CHECK(sections[0][4][1].wide);
}

TEST_CASE("there is no row for a drop until there has been one") {
	CHECK(Shown(ViewFull, SomeFigures()).size() == 1);
	CHECK(Sections(ViewLine, { FigureLastDrop }, SomeFigures()).empty());
	CHECK(Sections(ViewFull, { FigureLastDrop }, SomeFigures()).empty());
}

TEST_CASE("figures are shown in the order they were chosen in") {
	Figures figures = SomeFigures();
	figures.deaths = 2;
	const std::vector<Section> sections = Sections(ViewCompact,
		{ FigureDeaths, FigureSessionTime, FigurePlayed }, figures);
	REQUIRE(sections.size() == 1);
	REQUIRE(sections[0].size() == 2);
	CHECK(Text(sections[0][0]) == "Deaths 2 Session 1:12:34");
	CHECK(Text(sections[0][1]) == "Played 58:10");
}

TEST_CASE("a drop in the middle keeps its place, with the rest going on under it") {
	Figures figures = SomeFigures();
	figures.lastDrop = "Ist Rune";
	const std::vector<Section> sections = Sections(ViewFull,
		{ FigureSessionTime, FigureLastDrop, FigurePlayed }, figures);
	REQUIRE(sections.size() == 1);
	REQUIRE(sections[0].size() == 3);
	CHECK(Text(sections[0][0]) == "Session 1:12:34");
	CHECK(Text(sections[0][1]) == "Drop Ist Rune");
	CHECK(Text(sections[0][2]) == "Played 58:10");
}

TEST_CASE("a choice is read back as it was written") {
	for (int view = 0; view < ViewCount; view++)
		CHECK(Read(Write(DefaultOf((View)view)), ViewLine) == DefaultOf((View)view));
	CHECK(Write(DefaultOf(ViewLine)) == "session, game, xp");

	const Choice every = Others({});
	CHECK(every.size() == FigureCount);
	CHECK(Read(Write(every), ViewLine) == every);
}

TEST_CASE("a choice written by hand is read for what it names") {
	CHECK(Read("Kills,DEATHS", ViewLine) == Choice{ FigureKills, FigureDeaths });
	CHECK(Read("kills, nonsense, , kills, xp", ViewLine) == Choice{ FigureKills, FigureSessionRate });
	CHECK(Read("", ViewLine) == DefaultOf(ViewLine));
	CHECK(Read("nonsense", ViewFull) == DefaultOf(ViewFull));
}

TEST_CASE("a figure is put at a place, and only once") {
	Choice choice = { FigureSessionTime, FigureGame };
	Put(choice, FigureKills, 1);
	CHECK(choice == Choice{ FigureSessionTime, FigureKills, FigureGame });
	Put(choice, FigureDeaths, 99);
	CHECK(choice == Choice{ FigureSessionTime, FigureKills, FigureGame, FigureDeaths });
}

TEST_CASE("a figure already there moves to the place it is put at") {
	Choice choice = { FigureSessionTime, FigureGame, FigureKills };
	Put(choice, FigureSessionTime, 2);
	CHECK(choice == Choice{ FigureGame, FigureKills, FigureSessionTime });
	Put(choice, FigureSessionTime, 0);
	CHECK(choice == Choice{ FigureSessionTime, FigureGame, FigureKills });
	Put(choice, FigureGame, 1);
	CHECK(choice == Choice{ FigureSessionTime, FigureGame, FigureKills });
}

TEST_CASE("the last figure of a view cannot be taken out") {
	Choice choice = { FigureSessionTime, FigureGame };
	CHECK_FALSE(Remove(choice, FigureKills));
	CHECK(Remove(choice, FigureSessionTime));
	CHECK_FALSE(Remove(choice, FigureGame));
	CHECK(choice == Choice{ FigureGame });
}

TEST_CASE("what is not in a choice is offered in its own order") {
	const Choice others = Others(DefaultOf(ViewFull));
	CHECK(others == Choice{ FigureGained, FigureProgress, FigureToLevel, FigureLevels,
		FigureUniques, FigureDrops });
}

TEST_CASE("every figure has a name, something said of it, and a value") {
	for (int figure = 0; figure < FigureCount; figure++) {
		CHECK(std::string(NameOf((Figure)figure)) != "");
		CHECK(std::string(AboutOf((Figure)figure)) != "");
		CHECK(ValueOf((Figure)figure, Sample()) != "");
		CHECK(ValueOf((Figure)figure, Sample()) != "-");
	}
}

TEST_CASE("the way to the next level is worked out at the session's rate") {
	SessionModel model;
	model.Apply({ 0, Joined{ "a", 2, 80, 1000 } });
	model.Apply({ 5 * kSecond, Experience{ 2000 } });

	const Figures figures = FiguresOf(model, 10 * kSecond, { 0, 4000 });
	CHECK(figures.gained == 1000);
	CHECK(figures.level == 80);
	CHECK(ValueOf(FigureProgress, figures) == "50.0%");
	CHECK(ValueOf(FigureToLevel, figures) == "0:20");
	CHECK(Text(Sections(ViewCompact, { FigureProgress }, figures)[0][0]) == "Level 80 50.0%");
}

TEST_CASE("the last level there is has no way to the next") {
	SessionModel model;
	model.Apply({ 0, Joined{ "a", 2, 99, 1000 } });
	const Figures figures = FiguresOf(model, 10 * kSecond, { 0, 0 });
	CHECK(ValueOf(FigureProgress, figures) == "-");
	CHECK(ValueOf(FigureToLevel, figures) == "-");
}

TEST_CASE("the figures of a view are read off the session at the moment asked about") {
	SessionModel model;
	model.Apply({ 0, Joined{ "baal-1", 2, 80, 0 } });
	model.Apply({ 20 * kSecond, Left() });
	model.Apply({ 30 * kSecond, Joined{ "baal-2", 2, 80, 0 } });
	model.Apply({ 35 * kSecond, Experience{ 6000 } });

	const Figures figures = FiguresOf(model, 40 * kSecond, { 0, 0 });
	CHECK(figures.sessionMs == 40 * kSecond);
	CHECK(figures.playedMs == 30 * kSecond);
	CHECK(figures.gameMs == 10 * kSecond);
	CHECK(figures.games == 2);
	CHECK(figures.gameRate == doctest::Approx(600.0));
	CHECK(figures.playedRate == doctest::Approx(200.0));
	CHECK(figures.recentRate == doctest::Approx(200.0));
}

TEST_CASE("the figures say what has died and what last dropped") {
	SessionModel model;
	model.Apply({ 0, Joined{ "a", 2, 80, 0 } });
	model.Apply({ 1 * kSecond, Killed{ 131, 571, "Minion of Destruction", TierNormal, 7 } });
	model.Apply({ 2 * kSecond, Died() });
	model.Apply({ 3 * kSecond, Dropped{ 1, "Ring", "rin", 6, 9, 3, 131, "" } });
	model.Apply({ 4 * kSecond, Dropped{ 2, "Ist Rune", "r24", 2, 8, 1, 131, "" } });

	const Figures figures = FiguresOf(model, 10 * kSecond, { 0, 0 });
	CHECK(figures.kills == 7);
	CHECK(figures.deaths == 1);
	CHECK(figures.lastDrop == "Ist Rune");
}
