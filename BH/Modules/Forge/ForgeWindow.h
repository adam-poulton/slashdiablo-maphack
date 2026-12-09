#pragma once
#include "../Window/WindowModule.h"

class ItemPanel;
class MarkerPanel;
class MonsterPanel;
class TownsfolkPanel;

namespace ItemForge {
	struct Rule;
}

namespace MonsterMarks {
	struct Rule;
}

// The Forge: the window things on the map are styled in, a tab per kind of
// thing, and with them the rules items are shown and hidden by. It owns the window and its hotkey; each tab is a MarkerPanel, built from
// the registry, which knows nothing of which module's markers it shows.
//
// What is styled here is kept in the Forge's own file rather than in
// BH_settings.cfg (see ForgeFile).
class ForgeWindow : public WindowModule {
	private:
		MarkerPanel* clickables;
		MonsterPanel* monsters;
		TownsfolkPanel* townsfolk;
		ItemPanel* items;

	protected:
		std::vector<ChatCommand> GetOwnCommands();
		void OnOpenStateChanged(bool open);

	public:
		ForgeWindow() : WindowModule("Forge", "Show Forge", "None"),
			clickables(NULL), monsters(NULL), townsfolk(NULL), items(NULL) {};

		void OnLoad();

		// Adds a rule and opens the window in front with it picked, for a window
		// that makes one out of what it shows.
		void AddItemRule(const ItemForge::Rule& rule);
		void AddMonsterRule(const MonsterMarks::Rule& rule);
};
