#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include "../../Catalogue/Bestiary.h"
#include "../Window/UIPanel.h"
#include "BestiaryView.h"
#include "CodexSummary.h"

// The monsters panel: every monster the bestiary holds that is fought at the
// difficulty chosen, under its kind, with its life and what it resists.
//
// The row in hand is described in the docked pane: the monster standing, as the
// game draws it, what it is, its level and life, its resistances, and the areas
// it is found in with its level and life in each. An area there is a link to
// the Areas panel, and the monster a super unique is one of is a link to that
// monster's row.
//
// A monster starts a rule in the Forge's Monsters tab that matches it and
// nothing else, by its plus or the link under its description.
class MonsterTab : public UIPanel {
	private:
		Drawing::Listhook* list;
		CodexSummary* summary;

		// The difficulty the figures are for, which the window's panels share,
		// and the one the rows were last built for.
		unsigned int* difficulty;
		unsigned int shownDifficulty;

		// The players the life, the damage and the experience are for, and the
		// count the rows were last built for.
		unsigned int players;
		unsigned int shownPlayers;

		// Whether a monster is pictured, which is a setting of the window's, and
		// whether the description in the pane was built with one.
		const bool* pictured;
		bool shownPictured;

		// Where a link leads, by the place in the book of what it names.
		std::function<void(int)> toMonster, toArea;

		// The monster each row stands for by its place in the book, -1 for a
		// heading.
		std::vector<int> rowMonsters;
		unsigned int shownCount;	// rows that are monsters, for the status line

		std::string search;			// what the player typed, always lowercase
		int shownSummary;			// row the summary was built for, or -1
		bool loaded;
		bool needsRefresh;
		bool keepSelection;			// the rows about to be pushed are the same monsters

		// The monster a link asked for, selected at the next draw. -1 for none.
		std::atomic<int> wanted;
		BestiaryView::RestingPointer pointer;

		// The columns follow the list's width: the level and the life are listed
		// only where the names and the resistances leave them room.
		unsigned int columnsFor;	// the list width they were chosen for, 0 for none yet
		bool withLife, withLevel;

		void FitColumns();
		void PushRows();
		int RowOf(int monster);
		void OpenWanted();

		std::vector<Drawing::TooltipLine> Lines(int monster);
		void FillPane(Drawing::Scrollhook* pane, unsigned int width, int monster);
		void UpdateSummary();

	public:
		MonsterTab(Drawing::UI* ui, unsigned int* difficulty, const bool* pictured);

		void SetLinks(std::function<void(int)> monster, std::function<void(int)> area);

		// Brings a monster's row into view and selects it, at the next draw. The
		// difficulty follows where the monster is not fought at the one chosen.
		void Open(int monster);

		std::vector<ChatCommand> GetCommands();
		void OnDraw();
		bool OnKey(bool up, BYTE key);
		void OnClose();
		void Search(const std::string& text);
		void OnSearchSubmitted();
		std::string GetSearchPlaceholder();
		std::string GetStatus();
};
