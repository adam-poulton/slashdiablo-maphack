#pragma once
#include <string>
#include <vector>
#include "Combohook.h"
#include "../Inputhook/Inputhook.h"

namespace Drawing {
	// Between a row's box and its option.
	#define MULTI_COMBO_GAP		::Drawing::Tokens::Space::S

	// The space round the search box over the rows.
	#define MULTI_COMBO_SEARCH_PAD	::Drawing::Tokens::Space::XS

	class MultiCombohook;

	// The group the search box of a dropdown is in, which puts it at the top of
	// the open list and shows it only while the list is open.
	class MultiComboContent : public HookGroup {
		private:
			MultiCombohook* box;
		public:
			MultiComboContent(MultiCombohook* owner) : box(owner) {};

			unsigned int GetX();
			unsigned int GetY();
			unsigned int GetXSize();
			unsigned int GetYSize();
			bool IsActive();
			bool IsEnabled();
			HookVisibility GetVisibility();
			HookGroup* GetWindow();
	};

	// A dropdown any number of whose options are chosen at once. Each row of its
	// list has a box that is ticked while the option is chosen, a click on a row
	// ticks or clears it, and the list stays open until it is clicked away from.
	// The closed box says what is chosen: the placeholder while nothing is, the
	// options by name while they fit, and otherwise how many there are.
	//
	// One with more options than are worth scrolling through is searchable: its
	// list opens with the caret in a search box over the rows, and the options
	// already chosen ahead of the rest.
	class MultiCombohook : public Combohook {
		private:
			std::vector<bool> chosen;	// by option, and as long as there are options
			std::string placeholder;

			// The row the keyboard is on in the open list, or -1 until an arrow key
			// or a search has put it on one.
			int cursor;

			// The search box, or NULL for a list without one, and what the rows
			// were last found for.
			MultiComboContent* content;
			Inputhook* search;
			std::string needle;
			std::vector<unsigned int> order;	// every option, as the open list has them
			bool pressedSearch;		// the mouse went down in the search box
			bool wasMarked;			// a key had put the keyboard on the box that was opened

			void Toggle(unsigned int index);
			void StepCursor(int step);
			void Find();
			std::string Summary(unsigned int room);

		protected:
			void DrawValue(unsigned int x, unsigned int y, unsigned int width,
				unsigned int room, bool enabled);
			void DrawOption(unsigned int index, unsigned int x, unsigned int y,
				unsigned int width, unsigned int room, TextColor color);
			bool IsMarked(unsigned int index);
			bool Choose(unsigned int index);
			unsigned int OptionExtra();
			unsigned int HeaderHeight();
			void OnOpened();
			void OnShut();

		public:
			// The placeholder is what the closed box says while nothing is chosen,
			// which is every option allowed: "Any base type".
			MultiCombohook(HookGroup* group, unsigned int x, unsigned int y, unsigned int xSize,
				std::vector<std::string> options, std::string placeholder);
			~MultiCombohook();

			// Puts a search box over the rows of the open list.
			void SetSearchable();
			bool IsListOpen() { return IsOpen(); };

			// Replaces what the box offers, with none of it chosen.
			void SetOptions(const std::vector<std::string>& newOptions);

			// The options chosen, by their place among the options, in that order.
			std::vector<unsigned int> GetChosen();
			void SetChosen(const std::vector<unsigned int>& indices);
			void ClearChosen() { SetChosen(std::vector<unsigned int>()); };

			// Wide enough for the placeholder and for any one option by name.
			unsigned int GetNaturalXSize();

			// With the keyboard on the box, the up and down arrows open the list
			// and walk it, and Enter or the space bar ticks or clears the option
			// they are on. With them on no option, the two open and shut the list.
			bool OnFocusKey(bool up, BYTE key);

			// With a search box, the open list has every key but Tab: the arrows
			// walk it, Enter ticks or clears the option they are on, which is the
			// first one found until they move, and the rest is typed.
			bool OnKey(bool up, BYTE key, LPARAM lParam);
			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
			void DrawOverlay();
	};
};
