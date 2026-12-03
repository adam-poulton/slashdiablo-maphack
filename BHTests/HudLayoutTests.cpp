#include "doctest.h"
#include <set>
#include <string>
#include <vector>
#include "Modules/Session/HudLayout.h"
#include "Modules/Tracking/PlayFormat.h"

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

SessionModel::KillCounts Killing(unsigned int normal, unsigned int champions, unsigned int uniques) {
	SessionModel::KillCounts kills;
	kills.byTier[TierNormal] = normal;
	kills.byTier[TierChampion] = champions;
	kills.byTier[TierUnique] = uniques;
	return kills;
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
	CHECK(Text(rows[1]) == "Game 7 Game time 3:21");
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

TEST_CASE("the full view has a figure to a row, named in full") {
	Figures figures = SomeFigures();
	figures.kills = Killing(1690, 14, 9);
	figures.deaths = 1;
	figures.lastDrop = "Ist Rune";

	const std::vector<Section> sections = Shown(ViewFull, figures);
	REQUIRE(sections.size() == 1);
	const Section& rows = sections[0];
	REQUIRE(rows.size() == DefaultOf(ViewFull).size());
	for (const Row& row : rows)
		CHECK(row.size() == 2);
	CHECK(Text(rows[0]) == "Session time 1:12:34");
	CHECK(Text(rows[1]) == "Game number 7");
	CHECK(Text(rows[2]) == "Game time 3:21");
	CHECK(Text(rows[7]) == "Kills 1,713");
	CHECK(Text(rows[9]) == "Champion kills 14");
	CHECK(Text(rows.back()) == "Last drop Ist Rune");
	// With nothing beside it, a drop's name ends where the figures over it do.
	CHECK_FALSE(rows.back()[1].left);
}

TEST_CASE("the same figures are told apart in every view") {
	const Choice choice = { FigurePlayed, FigureKillsPerMinute, FigureChampions };
	const Figures figures = SomeFigures();
	CHECK(Sections(ViewLine, choice, figures)[0].size() == 1);
	CHECK(Sections(ViewCompact, choice, figures)[0].size() == 2);
	CHECK(Sections(ViewFull, choice, figures)[0].size() == 3);
	CHECK(Text(Sections(ViewCompact, choice, figures)[0][0]) == "Played 58:10 Kills/m 0.00");
	CHECK(Text(Sections(ViewFull, choice, figures)[0][1]) == "Kills/m 0.00");
}

TEST_CASE("text of any length has a row to itself, against the left, and widens nothing") {
	Figures figures = SomeFigures();
	figures.lastDrop = "Ist Rune";
	figures.area = "Throne of Destruction";
	for (Figure figure : { FigureLastDrop, FigureArea }) {
		const Section rows = Sections(ViewCompact, { FigurePlayed, figure, FigureDeaths }, figures)[0];
		REQUIRE(rows.size() == 3);
		REQUIRE(rows[1].size() == 2);
		CHECK(rows[1][1].left);
		CHECK(rows[1][1].wide);
	}
}

TEST_CASE("the game's number and its time are apart, and a line names the two once") {
	const Figures figures = SomeFigures();
	CHECK(ValueOf(FigureGameNumber, figures) == "7");
	CHECK(ValueOf(FigureGameTime, figures) == "3:21");
	CHECK(Text(Sections(ViewLine, { FigureGameNumber, FigureGameTime }, figures)[0][0]) == "Game 7 3:21");
	CHECK(Text(Sections(ViewLine, { FigureGameTime, FigureGameNumber }, figures)[0][0]) ==
		"Game time 3:21 Game 7");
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
	const std::vector<Section> sections = Sections(ViewCompact,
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
	CHECK(Write(DefaultOf(ViewLine)) == "session, game, gametime, xp");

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
	Choice choice = { FigureSessionTime, FigureGameNumber };
	Put(choice, FigureKills, 1);
	CHECK(choice == Choice{ FigureSessionTime, FigureKills, FigureGameNumber });
	Put(choice, FigureDeaths, 99);
	CHECK(choice == Choice{ FigureSessionTime, FigureKills, FigureGameNumber, FigureDeaths });
}

TEST_CASE("a figure already there moves to the place it is put at") {
	Choice choice = { FigureSessionTime, FigureGameNumber, FigureKills };
	Put(choice, FigureSessionTime, 2);
	CHECK(choice == Choice{ FigureGameNumber, FigureKills, FigureSessionTime });
	Put(choice, FigureSessionTime, 0);
	CHECK(choice == Choice{ FigureSessionTime, FigureGameNumber, FigureKills });
	Put(choice, FigureGameNumber, 1);
	CHECK(choice == Choice{ FigureSessionTime, FigureGameNumber, FigureKills });
}

TEST_CASE("the last figure of a view cannot be taken out") {
	Choice choice = { FigureSessionTime, FigureGameNumber };
	CHECK_FALSE(Remove(choice, FigureKills));
	CHECK(Remove(choice, FigureSessionTime));
	CHECK_FALSE(Remove(choice, FigureGameNumber));
	CHECK(choice == Choice{ FigureGameNumber });
}

TEST_CASE("what is not in a choice is offered in its own order") {
	const Choice others = Others({ FigureSessionTime, FigureAverageGame });
	REQUIRE(others.size() == FigureCount - 2);
	CHECK(others[0] == FigurePlayed);
	CHECK(others[1] == FigureGamesPerHour);
	CHECK(others.back() == FigurePing);
}

TEST_CASE("the figures of a group are offered together") {
	std::set<std::string> groups;
	std::string group;
	for (int figure = 0; figure < FigureCount; figure++) {
		const std::string now = GroupOf((Figure)figure);
		CHECK(now != "");
		if (now != group)
			CHECK(groups.insert(now).second);
		group = now;
	}
}

TEST_CASE("no two figures share a name, in the window or in the config") {
	std::set<std::string> names, words;
	for (int figure = 0; figure < FigureCount; figure++) {
		CHECK(names.insert(NameOf((Figure)figure)).second);
		CHECK(words.insert(Write({ (Figure)figure })).second);
	}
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
	CHECK(figures.kills.Total() == 7);
	CHECK(figures.deaths == 1);
	CHECK(figures.lastDrop == "Ist Rune");
}

TEST_CASE("kills are told by kind and by the minute and second, over the time played") {
	SessionModel model;
	model.Apply({ 0, Joined{ "a", 2, 80, 0 } });
	model.Apply({ 0, Killed{ 131, 571, "Minion of Destruction", TierNormal, 90 } });
	model.Apply({ 0, Killed{ 131, 571, "Minion of Destruction", TierChampion, 6 } });
	model.Apply({ 60 * kSecond, Left() });
	model.Apply({ 100 * kSecond, Joined{ "b", 2, 80, 0 } });
	model.Apply({ 100 * kSecond, Killed{ 131, 571, "Minion of Destruction", TierNormal, 20 } });
	model.Apply({ 100 * kSecond, Killed{ 131, 571, "Minion of Destruction", TierChampion, 4 } });
	model.Apply({ 100 * kSecond, Notable{ 131, 571, "Lister the Tormentor", "Minion of Destruction",
		TierSuperUnique, 65 } });

	// A minute, and then another with forty seconds between them.
	const Figures figures = FiguresOf(model, 160 * kSecond, { 0, 0 });
	CHECK(ValueOf(FigureKills, figures) == "121");
	CHECK(ValueOf(FigureKillsPerMinute, figures) == "60.5");
	CHECK(ValueOf(FigureKillsPerSecond, figures) == "1.01");
	CHECK(ValueOf(FigureChampions, figures) == "10");
	CHECK(ValueOf(FigureChampionsPerMinute, figures) == "5.00");
	CHECK(ValueOf(FigureChampionsPerSecond, figures) == "0.08");
	CHECK(ValueOf(FigureUniques, figures) == "1");
	CHECK(ValueOf(FigureUniquesPerMinute, figures) == "0.50");
	CHECK(ValueOf(FigureUniquesPerSecond, figures) == "0.01");

	CHECK(ValueOf(FigureGameKills, figures) == "25");
	CHECK(ValueOf(FigureGameKillsPerMinute, figures) == "25.0");
	CHECK(ValueOf(FigureGameKillsPerSecond, figures) == "0.42");
	CHECK(ValueOf(FigureGameChampions, figures) == "4");
	CHECK(ValueOf(FigureGameChampionsPerMinute, figures) == "4.00");
	CHECK(ValueOf(FigureGameUniques, figures) == "1");
	CHECK(ValueOf(FigureGameUniquesPerMinute, figures) == "1.00");

	CHECK(ValueOf(FigureLastKills, figures) == "96");
	CHECK(ValueOf(FigureLastChampions, figures) == "6");
	CHECK(ValueOf(FigureLastUniques, figures) == "0");
}

TEST_CASE("what games come to is worked out of those that are over") {
	SessionModel model;
	model.Apply({ 0, Joined{ "a", 2, 80, 1000 } });
	model.Apply({ 100 * kSecond, Experience{ 3000 } });
	Figures figures = FiguresOf(model, 100 * kSecond, { 0, 10000 });
	for (Figure figure : { FigureAverageGame, FigureGamesPerHour, FigureGamesToLevel, FigureLastTime,
			FigureLastGained, FigureLastRate, FigureLastKills, FigureLastChampions, FigureLastUniques })
		CHECK(ValueOf(figure, figures) == "-");

	model.Apply({ 100 * kSecond, Left() });
	model.Apply({ 120 * kSecond, Joined{ "b", 2, 80, 3000 } });
	model.Apply({ 170 * kSecond, Experience{ 4000 } });
	model.Apply({ 180 * kSecond, Left() });
	model.Apply({ 200 * kSecond, Joined{ "c", 2, 80, 4000 } });
	model.Apply({ 210 * kSecond, Experience{ 4500 } });
	figures = FiguresOf(model, 210 * kSecond, { 0, 10000 });
	CHECK(ValueOf(FigureAverageGame, figures) == "1:20");
	CHECK(ValueOf(FigureGamesPerHour, figures) == "40.0");
	// 5,500 to go at 1,500 a game.
	CHECK(ValueOf(FigureGamesToLevel, figures) == "4");
	CHECK(ValueOf(FigureGameGained, figures) == PlayFormat::ShortAmount(500));
	CHECK(ValueOf(FigureLastTime, figures) == "1:00");
	CHECK(ValueOf(FigureLastGained, figures) == PlayFormat::ShortAmount(1000));
	CHECK(ValueOf(FigureLastRate, figures) == PlayFormat::ShortRate(1000.0 / 60.0));
}

TEST_CASE("a game is told by its name, its players and where the character is in it") {
	SessionModel model;
	model.Apply({ 0, Joined{ "baal-1", 2, 80, 0 } });
	model.Apply({ 0, AreaEntered{ 131, false, "Throne of Destruction" } });
	model.Apply({ 0, Players{ 8 } });
	model.Apply({ 10 * kSecond, Players{ 5 } });
	Scene scene;
	scene.areaLevel = 85;
	Figures figures = FiguresOf(model, 20 * kSecond, { 0, 0 }, scene);
	CHECK(ValueOf(FigureGameName, figures) == "baal-1");
	CHECK(ValueOf(FigurePlayers, figures) == "5");
	CHECK(ValueOf(FigureArea, figures) == "Throne of Destruction");
	CHECK(ValueOf(FigureAreaLevel, figures) == "85");

	model.Apply({ 20 * kSecond, Left() });
	figures = FiguresOf(model, 30 * kSecond, { 0, 0 });
	for (Figure figure : { FigureGameName, FigurePlayers, FigureArea, FigureAreaLevel })
		CHECK(ValueOf(figure, figures) == "-");
}

TEST_CASE("the time of day is told on a twelve hour clock") {
	Figures figures = {};
	const auto at = [&figures](int hour, int minute) {
		figures.scene.hour = hour;
		figures.scene.minute = minute;
		return ValueOf(FigureTimeOfDay, figures);
	};
	CHECK(at(0, 5) == "12:05 AM");
	CHECK(at(9, 30) == "9:30 AM");
	CHECK(at(12, 0) == "12:00 PM");
	CHECK(at(21, 26) == "9:26 PM");
	CHECK(at(-1, 0) == "-");
}

TEST_CASE("how often something happens is told to about three figures") {
	CHECK(PlayFormat::Often(0.0) == "0.00");
	CHECK(PlayFormat::Often(0.476) == "0.48");
	CHECK(PlayFormat::Often(9.996) == "10.0");
	CHECK(PlayFormat::Often(29.44) == "29.4");
	CHECK(PlayFormat::Often(99.96) == "100");
	CHECK(PlayFormat::Often(1250.4) == "1,250");
}
