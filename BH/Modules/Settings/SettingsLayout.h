#pragma once
#include <set>
#include <string>
#include <vector>

/*
 * Where every setting is shown: the pages of the settings window, the sections
 * of each, and the order of both. Kept apart from the registry and from every
 * hook, so it can be worked through without a game.
 *
 * A page is something a player sets up, not a kind of control: a feature's
 * switches, colours and keys are together on its page. The Performance page is
 * for what only makes the game quicker or smoother, whichever part of it that
 * is in. A module names the section a setting belongs to and nothing else, so
 * it cannot put one on a page that does not exist or spell a section two ways.
 */
namespace Settings {

// A section of a page. The order here is the order of the table below, which is
// the order they are shown in.
enum class Section {
	AutomapReveal,
	AutomapMonsters,
	AutomapObjects,
	AutomapMissiles,
	AutomapPaths,
	AutomapRanges,
	AutomapText,

	ScreenScene,
	ScreenExperience,
	ScreenOverlays,
	ScreenCharacterStats,

	ItemsFilter,
	ItemsGround,
	ItemsDetails,
	ItemsNotifications,
	ItemsLinks,
	ItemsExport,

	VendorsHighlights,
	VendorsNpcs,
	VendorsGambling,

	ControlsSkills,
	ControlsMovement,
	ControlsBelt,
	ControlsClicks,

	LobbyAccounts,
	LobbyCreating,
	LobbyGameList,
	LobbyJoining,

	PerformanceLoading,
	PerformanceFrameRate,

	SessionTracker,
	SessionHud,
	SessionKeys,

	RaceTimer,
	RaceHud,
	RaceKeys,

	CodexImages,
	CodexKeys,

	ForgeKeys,

	InterfaceWindows,
	InterfaceConfig,

	// What another window shows on a tab of its own: how the Forge draws each
	// kind of marker, and what each view of the session HUD holds. Registered so
	// that they are remembered, reverted and told of as every setting is, and
	// under no group, which is what keeps them out of the settings window.
	ForgeItems,
	ForgeClickables,
	ForgeMonsters,
	ForgeTownsfolk,
	SessionHudFigures,

	Count
};

namespace Layout {

struct Place {
	Section id;
	const char* group;		// the caption a page is listed under, NULL outside the settings window
	const char* page;
	const char* section;
};

// A row for each section, in the order of the enum. The sections of a page are
// together, and so are the pages of a group.
inline const Place* Table() {
	static const Place table[] = {
		{ Section::AutomapReveal,		"Game", "Automap", "Reveal" },
		{ Section::AutomapMonsters,		"Game", "Automap", "Monsters" },
		{ Section::AutomapObjects,		"Game", "Automap", "Chests and shrines" },
		{ Section::AutomapMissiles,		"Game", "Automap", "Missiles" },
		{ Section::AutomapPaths,		"Game", "Automap", "Paths" },
		{ Section::AutomapRanges,		"Game", "Automap", "Ranges" },
		{ Section::AutomapText,			"Game", "Automap", "Automap text" },

		{ Section::ScreenScene,			"Game", "Screen", "Scene" },
		{ Section::ScreenExperience,	"Game", "Screen", "Experience meter" },
		{ Section::ScreenOverlays,		"Game", "Screen", "Overlays" },
		{ Section::ScreenCharacterStats, "Game", "Screen", "Character stats" },

		{ Section::ItemsFilter,			"Game", "Items", "Filter" },
		{ Section::ItemsGround,			"Game", "Items", "On the ground" },
		{ Section::ItemsDetails,		"Game", "Items", "Item details" },
		{ Section::ItemsNotifications,	"Game", "Items", "Notifications" },
		{ Section::ItemsLinks,			"Game", "Items", "Chat links" },
		{ Section::ItemsExport,			"Game", "Items", "Stash export" },

		{ Section::VendorsHighlights,	"Game", "Vendors", "Shop highlights" },
		{ Section::VendorsNpcs,			"Game", "Vendors", "NPCs" },
		{ Section::VendorsGambling,		"Game", "Vendors", "Gambling" },

		{ Section::ControlsSkills,		"Game", "Controls", "Skills" },
		{ Section::ControlsMovement,	"Game", "Controls", "Movement" },
		{ Section::ControlsBelt,		"Game", "Controls", "Potions and portals" },
		{ Section::ControlsClicks,		"Game", "Controls", "Item clicks" },

		{ Section::LobbyAccounts,		"Game", "Lobby", "Accounts" },
		{ Section::LobbyCreating,		"Game", "Lobby", "Creating a game" },
		{ Section::LobbyGameList,		"Game", "Lobby", "Game list" },
		{ Section::LobbyJoining,		"Game", "Lobby", "Joining" },

		{ Section::PerformanceLoading,	"Game", "Performance", "Loading and leaving" },
		{ Section::PerformanceFrameRate, "Game", "Performance", "Frame rate" },

		{ Section::SessionTracker,		"Tools", "Session", "Session tracker" },
		{ Section::SessionHud,			"Tools", "Session", "HUD" },
		{ Section::SessionKeys,			"Tools", "Session", "Keys" },

		{ Section::RaceTimer,			"Tools", "Race", "Race timer" },
		{ Section::RaceHud,				"Tools", "Race", "HUD" },
		{ Section::RaceKeys,			"Tools", "Race", "Keys" },

		{ Section::CodexImages,			"Tools", "Codex", "Images" },
		{ Section::CodexKeys,			"Tools", "Codex", "Keys" },

		{ Section::ForgeKeys,			"Tools", "Forge", "Keys" },

		{ Section::InterfaceWindows,	"BH", "Interface", "Windows" },
		{ Section::InterfaceConfig,		"BH", "Interface", "Config" },

		{ Section::ForgeItems,			NULL, "Forge items", "" },
		{ Section::ForgeClickables,		NULL, "Forge clickables", "" },
		{ Section::ForgeMonsters,		NULL, "Forge monsters", "" },
		{ Section::ForgeTownsfolk,		NULL, "Forge townsfolk", "" },
		{ Section::SessionHudFigures,	NULL, "Session HUD figures", "" },
	};
	static_assert(sizeof(table) / sizeof(table[0]) == (size_t)Section::Count,
		"every section has a row in the table");
	return table;
}

inline unsigned int Count() {
	return (unsigned int)Section::Count;
}

inline const Place& Of(Section section) {
	return Table()[(unsigned int)section];
}

// Whether the settings window shows the section at all.
inline bool InSettingsWindow(Section section) {
	return Of(section).group != NULL;
}

// A page of the settings window and what is on it.
struct Page {
	std::string group;
	std::string name;
	std::vector<Section> sections;
};

// The pages of the settings window, in the order they are listed in.
inline std::vector<Page> Pages() {
	std::vector<Page> pages;
	for (unsigned int i = 0; i < Count(); i++) {
		const Place& place = Table()[i];
		if (!place.group)
			continue;
		if (pages.empty() || pages.back().name.compare(place.page) != 0) {
			Page page;
			page.group = place.group;
			page.name = place.page;
			pages.push_back(page);
		}
		pages.back().sections.push_back(place.id);
	}
	return pages;
}

// What a section's heading has to know of a setting under it to tell whether
// the section is switched on and off as a whole.
struct Member {
	std::string key;
	std::string parent;		// the key of the setting it depends on, or empty
	bool switches;			// it is on or off, and nothing else
	bool note;
};

// The setting a section is switched on and off by: its first, where that is a
// switch every other setting of the section depends on, straight or through
// another. Its place among the members, or -1 where the section has none: it
// opens with something else, has only the one setting, or holds a setting the
// first does not govern. A note is no setting, and is passed over.
inline int MasterOf(const std::vector<Member>& members) {
	if (members.empty() || !members[0].switches || members[0].key.empty())
		return -1;
	std::set<std::string> governed;
	governed.insert(members[0].key);
	bool any = false;
	for (size_t i = 1; i < members.size(); i++) {
		if (members[i].note)
			continue;
		if (governed.count(members[i].parent) == 0)
			return -1;
		if (!members[i].key.empty())
			governed.insert(members[i].key);
		any = true;
	}
	return any ? 0 : -1;
}

// The page that lists every binding a second time, under the name of the page
// each is set on. No section is on it, so the table has no row for it: it is
// the last page of the table's last group.
inline const char* HotkeysPage() {
	return "Hotkeys";
}

// The name a fold is remembered under, which is where its heading is read: a
// section's is its page and its heading, and the Hotkeys page's are that page
// and the page whose bindings the heading is over.
inline std::string FoldName(Section section) {
	const Place& place = Of(section);
	return std::string(place.page) + "/" + place.section;
}

inline std::string HotkeysFoldName(const std::string& page) {
	return std::string(HotkeysPage()) + "/" + page;
}

inline bool IsFoldName(const std::string& name) {
	for (unsigned int i = 0; i < Count(); i++) {
		const Place& place = Table()[i];
		if (!place.group)
			continue;
		if (FoldName(place.id).compare(name) == 0 || HotkeysFoldName(place.page).compare(name) == 0)
			return true;
	}
	return false;
}

// The folds as one line of text, and back. A name that is no fold of the
// settings window, as one from a build that had other sections, is passed over.
const char FoldSeparator = '|';

inline std::string FoldsToText(const std::set<std::string>& folded) {
	std::string text;
	for (const std::string& name : folded) {
		if (!IsFoldName(name))
			continue;
		if (!text.empty())
			text += FoldSeparator;
		text += name;
	}
	return text;
}

inline std::set<std::string> FoldsFromText(const std::string& text) {
	std::set<std::string> folded;
	size_t from = 0;
	while (from <= text.length()) {
		size_t to = text.find(FoldSeparator, from);
		if (to == std::string::npos)
			to = text.length();
		const std::string name = text.substr(from, to - from);
		if (IsFoldName(name))
			folded.insert(name);
		from = to + 1;
	}
	return folded;
}

}
}
