#include "doctest.h"
#include <set>
#include <string>
#include <vector>
#include "Modules/Settings/SettingsLayout.h"

/*
 * The table every setting is placed by: that a section is found at its own
 * row, and that the pages it makes are whole and in the order written.
 */

using namespace Settings;

TEST_CASE("a section is found at its own row of the table") {
	for (unsigned int i = 0; i < Layout::Count(); i++)
		CHECK((unsigned int)Layout::Table()[i].id == i);
	CHECK(std::string(Layout::Of(Section::VendorsGambling).section) == "Gambling");
	CHECK(std::string(Layout::Of(Section::VendorsGambling).page) == "Vendors");
}

TEST_CASE("the sections of a page are together, and the pages of a group") {
	std::set<std::string> pagesDone, groupsDone;
	std::string page, group;
	for (unsigned int i = 0; i < Layout::Count(); i++) {
		const Layout::Place& place = Layout::Table()[i];
		if (!place.group)
			continue;
		if (page != place.page) {
			CHECK(pagesDone.insert(place.page).second);
			page = place.page;
		}
		if (group != place.group) {
			CHECK(groupsDone.insert(place.group).second);
			group = place.group;
		}
	}
}

TEST_CASE("no page names a section twice") {
	std::set<std::string> seen;
	for (unsigned int i = 0; i < Layout::Count(); i++) {
		const Layout::Place& place = Layout::Table()[i];
		CHECK(seen.insert(std::string(place.page) + "/" + place.section).second);
	}
}

TEST_CASE("a section of the settings window has a name to be headed by") {
	for (unsigned int i = 0; i < Layout::Count(); i++) {
		const Layout::Place& place = Layout::Table()[i];
		if (place.group)
			CHECK(std::string(place.section).length() > 0);
	}
}

TEST_CASE("what another window shows is on no page of the settings window") {
	CHECK(Layout::InSettingsWindow(Section::AutomapReveal));
	CHECK(Layout::InSettingsWindow(Section::InterfaceConfig));
	CHECK_FALSE(Layout::InSettingsWindow(Section::ForgeItems));
	CHECK_FALSE(Layout::InSettingsWindow(Section::SessionHudFigures));

	for (const Layout::Page& page : Layout::Pages()) {
		for (Section section : page.sections)
			CHECK(Layout::InSettingsWindow(section));
	}
}

TEST_CASE("the pages are listed in the order of the table, each with its sections") {
	const std::vector<Layout::Page> pages = Layout::Pages();
	REQUIRE(pages.size() >= 2);
	CHECK(pages.front().group == "Game");
	CHECK(pages.front().name == "Automap");
	CHECK(pages.front().sections.front() == Section::AutomapReveal);
	CHECK(pages.front().sections.back() == Section::AutomapPerformance);
	CHECK(pages.back().name == "Interface");

	unsigned int placed = 0;
	for (const Layout::Page& page : pages) {
		CHECK_FALSE(page.sections.empty());
		for (Section section : page.sections) {
			CHECK(page.name == Layout::Of(section).page);
			CHECK(page.group == Layout::Of(section).group);
		}
		placed += (unsigned int)page.sections.size();
	}

	unsigned int shown = 0;
	for (unsigned int i = 0; i < Layout::Count(); i++)
		shown += Layout::Table()[i].group ? 1 : 0;
	CHECK(placed == shown);
}

static Layout::Member Switch(const char* key, const char* parent = "") {
	Layout::Member member = { key, parent, true, false };
	return member;
}

static Layout::Member Value(const char* key, const char* parent = "") {
	Layout::Member member = { key, parent, false, false };
	return member;
}

static Layout::Member Note() {
	Layout::Member member = { "", "", false, true };
	return member;
}

TEST_CASE("a section is switched by its first setting where the rest depend on it") {
	CHECK(Layout::MasterOf({ Switch("Show"), Value("Color", "Show"), Switch("Names", "Show") }) == 0);
	// Through another setting that itself depends on it.
	CHECK(Layout::MasterOf({ Switch("Track"), Switch("Keep", "Track"), Value("Count", "Keep") }) == 0);
	CHECK(Layout::MasterOf({ Switch("Show"), Note(), Value("Color", "Show") }) == 0);
}

TEST_CASE("a section with a setting its first does not govern has no switch") {
	CHECK(Layout::MasterOf({}) == -1);
	CHECK(Layout::MasterOf({ Switch("Show") }) == -1);
	CHECK(Layout::MasterOf({ Switch("Show"), Note() }) == -1);
	CHECK(Layout::MasterOf({ Switch("Show"), Value("Color", "Show"), Switch("Other") }) == -1);
	CHECK(Layout::MasterOf({ Value("Key"), Switch("Also", "Key") }) == -1);
	// Depending on a switch that is on another page is not depending on this one.
	CHECK(Layout::MasterOf({ Switch("Show", "Tracker"), Value("View", "Tracker") }) == -1);
	// A setting cannot be governed by one that comes after it.
	CHECK(Layout::MasterOf({ Switch("Show"), Value("Count", "Keep"), Switch("Keep", "Show") }) == -1);
}

TEST_CASE("folds are kept as the names of their headings") {
	std::set<std::string> folded;
	CHECK(Layout::FoldsToText(folded).empty());
	CHECK(Layout::FoldsFromText("").empty());

	folded.insert(Layout::FoldName(Section::ItemsFilter));
	folded.insert(Layout::FoldName(Section::AutomapReveal));
	folded.insert(Layout::HotkeysFoldName("Race"));
	const std::string text = Layout::FoldsToText(folded);
	CHECK(text == "Automap/Reveal|Hotkeys/Race|Items/Filter");
	CHECK(Layout::FoldsFromText(text) == folded);
}

TEST_CASE("a fold that names no heading of the window is passed over") {
	std::set<std::string> one;
	one.insert("Race/Keys");
	CHECK(Layout::FoldsFromText("Gone/Away|Race/Keys||Automap|Hotkeys/Gone") == one);

	std::set<std::string> forge;
	forge.insert(Layout::FoldName(Section::ForgeItems));
	forge.insert("Gone/Away");
	CHECK(Layout::FoldsToText(forge).empty());
}

TEST_CASE("every heading of the window has a fold name of its own") {
	std::set<std::string> names;
	for (unsigned int i = 0; i < Layout::Count(); i++) {
		const Section section = Layout::Table()[i].id;
		if (!Layout::InSettingsWindow(section))
			continue;
		const std::string name = Layout::FoldName(section);
		CHECK(name.find(Layout::FoldSeparator) == std::string::npos);
		CHECK(Layout::IsFoldName(name));
		CHECK(names.insert(name).second);
	}
	for (const Layout::Page& page : Layout::Pages()) {
		const std::string name = Layout::HotkeysFoldName(page.name);
		CHECK(Layout::IsFoldName(name));
		CHECK(names.insert(name).second);
	}
}

TEST_CASE("no page of the table has the Hotkeys page's name") {
	for (const Layout::Page& page : Layout::Pages())
		CHECK(page.name != Layout::HotkeysPage());
}
