#pragma once
#include <string>
#include <vector>
#include "Combohook.h"

namespace Drawing {
	// Between a row's box and its option.
	#define MULTI_COMBO_GAP		::Drawing::Tokens::Space::S

	// A dropdown any number of whose options are chosen at once. Each row of its
	// list has a box that is ticked while the option is chosen, a click on a row
	// ticks or clears it, and the list stays open until it is clicked away from.
	// The closed box says what is chosen: the placeholder while nothing is, the
	// options by name while they fit, and otherwise how many there are.
	class MultiCombohook : public Combohook {
		private:
			std::vector<bool> chosen;	// by option, and as long as there are options
			std::string placeholder;

			// The option the keyboard is on in the open list, or -1 until an arrow
			// key has put it on one.
			int cursor;

			void Toggle(unsigned int index);
			std::string Summary(unsigned int room);

		protected:
			void DrawValue(unsigned int x, unsigned int y, unsigned int width,
				unsigned int room, bool enabled);
			void DrawOption(unsigned int index, unsigned int x, unsigned int y,
				unsigned int width, unsigned int room, TextColor color);
			bool IsMarked(unsigned int index) { return (int)index == cursor; };
			bool Choose(unsigned int index);
			unsigned int OptionExtra();
			void OnShut() { cursor = -1; };

		public:
			// The placeholder is what the closed box says while nothing is chosen,
			// which is every option allowed: "Any base type".
			MultiCombohook(HookGroup* group, unsigned int x, unsigned int y, unsigned int xSize,
				std::vector<std::string> options, std::string placeholder);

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
	};
};
