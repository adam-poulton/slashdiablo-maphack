#pragma once
#include <string>
#include <vector>
#include "../Window/UIPanel.h"
#include "AffixRows.h"

// The affixes panel: every prefix and suffix the game rolls on a magic or a rare
// item, in a table of what each is called, the kinds of base it rolls on, what
// it grants with the range it grants it in, whether only a magic item carries
// it, and the affix level it rolls from.
//
// Read across rather than picked from, so the table has the whole of the panel
// and there is no pane beside it.
class AffixTab : public UIPanel {
	private:
		Drawing::Flexhook* root;
		Drawing::Tablehook* table;

		std::vector<AffixRows::Row> rows;	// every affix, once the catalogue has loaded

		// Which of the affixes are listed, and the choice the table was last
		// filled for.
		unsigned int kind;
		unsigned int shownKind;

		// The kinds of base the rows are narrowed to: what the box offers, and
		// what of it the table was last filled for. None chosen is every kind.
		Drawing::MultiCombohook* types;
		std::vector<std::string> typeNames;
		std::vector<unsigned int> shownTypes;

		std::string search;			// what the player typed, always lowercase
		unsigned int shownCount;	// the affixes listed, for the status line
		bool loaded;
		bool needsRefresh;

		void PushRows();

	public:
		AffixTab(Drawing::UI* ui);

		std::vector<ChatCommand> GetCommands();
		void OnDraw();
		bool OnKey(bool up, BYTE key);
		void OnClose();
		void Search(const std::string& text);
		std::string GetSearchPlaceholder();
		std::string GetStatus();
		unsigned int GetMinWidth();
};
