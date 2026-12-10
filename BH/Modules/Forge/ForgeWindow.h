#pragma once
#include <atomic>
#include "../Window/WindowModule.h"

namespace Drawing {
	class Dialoghook;
}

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
// What is styled here is kept in the Forge's own files rather than in
// BH_settings.cfg (see ForgeFile).
//
// A change is in force as soon as it is made, so it is seen on the map and on the
// ground as it is worked on, and is written to the files only when the player
// saves it. Until then the footer says it is unsaved and offers to save it or to
// discard it, which puts everything back as it was last saved, and the window
// asks which before it closes. While something just made is in hand on the tab
// in front, the footer offers to discard or to confirm that in place of those.
// What is unsaved as a game ends is kept as it is for the next game, still
// unsaved.
class ForgeWindow : public WindowModule {
	private:
		MarkerPanel* clickables;
		MonsterPanel* monsters;
		TownsfolkPanel* townsfolk;
		ItemPanel* items;

		// Over the screen, as a dialog is: what to do with what is unsaved.
		Drawing::Dialoghook* ask;

		// Whether anything is unsaved, as the window last worked it out while
		// drawing, for where the input is heard.
		std::atomic<bool> unsaved;

		// Asked for where the input is heard or by a click, and put to the
		// player as the window next draws.
		std::atomic<bool> closeAsked, discardAsked;

		bool Save();
		void Discard();

		// The tab in front, or NULL before there is one.
		MarkerPanel* FrontTab();

	protected:
		std::vector<ChatCommand> GetOwnCommands();
		void OnOpenStateChanged(bool open);
		std::string GetUpdated();
		void RevertUpdates();
		bool MayClose();

	public:
		ForgeWindow() : WindowModule("Forge", "Show Forge", "None"),
			clickables(NULL), monsters(NULL), townsfolk(NULL), items(NULL), ask(NULL),
			unsaved(false), closeAsked(false), discardAsked(false) {};
		~ForgeWindow();

		void OnLoad();
		void OnDraw();

		// Adds a rule and opens the window in front with it picked, for a window
		// that makes one out of what it shows.
		void AddItemRule(const ItemForge::Rule& rule);
		void AddMonsterRule(const MonsterMarks::Rule& rule);
};
