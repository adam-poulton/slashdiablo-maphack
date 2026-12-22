#pragma once
#include <vector>
#include "../../../Constants.h"
#include "../../Overlay.h"
#include "../../Atoms/Texthook/TextMetrics.h"

namespace Drawing {
	// Space between the frame and the text inside it: across, and the rows the
	// box and each option in its list are taller than a line of text, which
	// TextInset shares out above and below it.
	#define COMBO_PADDING_X			::Drawing::Tokens::Size::PadBox
	#define COMBO_PADDING_Y			4

	// Kept between a box's longest option and its arrow, in a box as wide as
	// its options ask.
	#define COMBO_ARROW_ROOM		::Drawing::Tokens::Space::S

	// The arrow: the square it is drawn in.
	#define COMBO_ARROW_SIZE		7

	// Where the list's scrollbar sits, in from the list's right edge.
	#define COMBO_SCROLLBAR_INSET	3

	class Combohook : public Hook, public Overlay {
		private:
			std::vector<std::string> options;
			std::vector<TextColor> optionColors;
			std::vector<unsigned int> optionValues;
			unsigned int xSize;
			unsigned int font;
			unsigned int* currentIndex;
			bool active;

			// Whether the box draws the arrow that says it has a list to open.
			bool arrow;

			// What the rows of the open list are, from the top down: options, by
			// their place among the options.
			std::vector<unsigned int> listed;

			// How many rows the open list has room for, 0 for one for every
			// option, and the first one it shows. Past that many it scrolls.
			unsigned int maxVisible;
			unsigned int scroll;

			// How wide the longest option is, or -1 until it is next measured.
			int widestOption;

			// While the list's thumb is held: how far down the thumb it was taken.
			bool dragging;
			int dragOffset;

			void Init(unsigned int xSize, unsigned int* index,
				std::vector<std::string> opts);

			// Opening and closing go through one place, so that the static below
			// cannot get out of step with it.
			void SetOpen(bool open);

			unsigned int WidestOption();

			// What an option's text is drawn in: its own colour where it has one,
			// and otherwise the one its state is drawn in.
			TextColor OptionColor(unsigned int index, TextColor state);

			unsigned int MaxScroll();
			void ScrollTo(int first);
			void ListAll();

			// Where the rows of the open list start and how far down they reach,
			// under whatever it has over them.
			unsigned int RowsTop() { return GetListY() + HeaderHeight(); };
			unsigned int RowsHeight() { return VisibleRows() * GetRowHeight(); };
			unsigned int GetRowY(unsigned int row) { return RowsTop() + (row - scroll) * GetRowHeight(); };

			// The scrollbar down the open list's right side, where it scrolls.
			unsigned int BarLeft();
			unsigned int ThumbHeight();
			unsigned int ThumbTop();
			bool InBar(unsigned int x, unsigned int y);

			// The option under a point, or -1 for none.
			int OptionAt(unsigned int x, unsigned int y);

		protected:
			// Whether a point is where the list hangs.
			bool InList(unsigned int x, unsigned int y);

			const std::string& OptionText(unsigned int index) { return options.at(index); };

			// How many rows there are to scroll through, and the option one is.
			unsigned int RowCount() { return (unsigned int)listed.size(); };
			unsigned int OptionOfRow(unsigned int row) { return listed.at(row); };

			// Makes the rows these options, in this order, from the top. The list
			// stays as tall as every option asks, so that nothing moves while a
			// search narrows it.
			void List(const std::vector<unsigned int>& indices);

			// The room the open list keeps over its rows.
			virtual unsigned int HeaderHeight() { return 0; };

			// Where an option's text is drawn from in a row that starts at x and is
			// width across, and how it is aligned against it.
			unsigned int ValueX(unsigned int x, unsigned int width);
			int ValueAlignment();

			bool IsOpen() { return active; };

			// Told as the list opens, and as it shuts, however it came to.
			virtual void OnOpened() {};
			virtual void OnShut() {};

			// Scrolls the open list no further than it takes to show a row.
			void Reveal(unsigned int row);

			// What the closed box says, in a box whose top left is at x and y, with
			// text no wider than room: the option in force.
			virtual void DrawValue(unsigned int x, unsigned int y, unsigned int width,
				unsigned int room, bool enabled);

			// Whether an option of the open list has the band behind it that says
			// where the box stands: the option in force.
			virtual bool IsMarked(unsigned int index) { return index == GetSelectedIndex(); };

			// Acts on an option clicked in the open list, and says whether the list
			// then shuts.
			virtual bool Choose(unsigned int index);

			// The room a row of the list takes past its option's text and the
			// padding either side of it.
			virtual unsigned int OptionExtra() { return 0; };

			// Draws one option, in the closed box or as a row of the open list, in
			// a row whose top left is at x and y, with text no wider than room. The
			// text is in the given colour, which says whether it is hovered or the
			// box is switched off.
			virtual void DrawOption(unsigned int index, unsigned int x, unsigned int y,
				unsigned int width, unsigned int room, TextColor color);

			// How tall a row of the open list is. The closed box's height, unless a
			// box draws its options taller than its text.
			virtual unsigned int GetRowHeight() { return GetYSize(); };

			// Told of an option picked from the list, once the value is set.
			virtual void OnSelected(unsigned int index) {};

		public:
			Combohook(HookVisibility visibility, unsigned int x, unsigned int y, unsigned int xSize, unsigned int* currentIndex, std::vector<std::string> options);
			Combohook(HookGroup* group, unsigned int x, unsigned int y, unsigned int xSize, unsigned int* currentIndex, std::vector<std::string> options);

			virtual ~Combohook() {};

			// Whether the box carries the arrow that says it has a list, and so
			// whether its value sits after the left inset or in the middle.
			//
			// A box whose options are one character each - a comparator, say -
			// is more arrow than value with one, and the arrow tells the player
			// nothing they would not find by clicking it. Such a box drops the
			// arrow and centres its value instead, which is also how its options
			// are then listed, so the one showing does not move as the list
			// opens over it.
			bool HasArrow() { return arrow; };
			void SetArrow(bool shown) { Lock(); arrow = shown; Unlock(); };

			// How many options the open list shows before it scrolls instead, 0
			// for every one.
			unsigned int GetMaxVisible() { return maxVisible; };
			void SetMaxVisible(unsigned int rows) { Lock(); maxVisible = rows; Unlock(); };

			// How many rows the open list has room for, and whether it scrolls to
			// show the rest.
			unsigned int VisibleRows();
			bool Scrolls() { return VisibleRows() < RowCount(); };

			std::vector<std::string> GetOptions() { return options; };
			unsigned int GetOptionCount() { return (unsigned int)options.size(); };

			// Replaces what the box offers, for options that follow what is being
			// edited. The value is left where it is.
			void SetOptions(const std::vector<std::string>& newOptions) {
				Lock();
				options = newOptions;
				widestOption = -1;
				ListAll();
				Unlock();
			};

			// Draws each option's text in a colour of its own, for options that are
			// colours. The band behind it is then all that says which is chosen and
			// which is under the mouse, and a box that is switched off is grey as any
			// other is. Both the box and its list are dark, so a colour too dark to
			// read on them is the caller's to give as another. An option past the end
			// of the list has no colour of its own, and an empty list takes them away.
			void SetOptionColors(const std::vector<TextColor>& colors) {
				Lock();
				optionColors = colors;
				Unlock();
			};

			// What the value behind the box is for each option, where that is a
			// number of its own and not the option's place in the list. Empty for
			// a value that is the place.
			void SetOptionValues(const std::vector<unsigned int>& values) {
				Lock();
				optionValues = values;
				Unlock();
			};

			unsigned int NewOption(std::string opt) {
				Lock();
				options.push_back(opt);
				widestOption = -1;
				ListAll();
				Unlock();
				return options.size() - 1;
			};
			//Clamped to the options there actually are. The value behind the box is
			//read from the config, so it can name an option that does not exist -
			//and the box draws the option it names, which threw rather than drew.
			//The value itself is left alone: it belongs to the module, not to us.
			unsigned int GetSelectedIndex() {
				if (!currentIndex || options.empty())
					return 0;
				for (unsigned int i = 0; i < optionValues.size() && i < options.size(); i++) {
					if (optionValues[i] == *currentIndex)
						return i;
				}
				if (!optionValues.empty())
					return (unsigned int)options.size() - 1;
				return (*currentIndex < options.size()) ?
					*currentIndex : (unsigned int)options.size() - 1;
			};
			void SetSelectedIndex(unsigned int index) {
				if (index >= options.size())
					return;
				Lock();
				*currentIndex = index < optionValues.size() ? optionValues[index] : index;
				Unlock();
			};

			unsigned int GetFont() { return font; };
			void SetFont(unsigned int newFont) { Lock(); font = newFont; widestOption = -1; Unlock(); };

			unsigned int GetXSize() { return xSize; };
			void SetXSize(unsigned int size) { Lock(); xSize = size; Unlock(); };

			// Wide enough for its longest option, and its arrow where it has one.
			virtual unsigned int GetNaturalXSize();
			void Resize(unsigned int width, unsigned int height) { if (width != xSize) SetXSize(width); };

			//The frame as drawn, not just the text in it.
			unsigned int GetYSize() { return BaselineOffset(GetFont()) + COMBO_PADDING_Y; };

			unsigned int GetTextInset() { return TextInset(GetFont(), GetYSize()); };

			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
			bool OnMouseWheel(int notches, unsigned int x, unsigned int y);

			// With the keyboard on the box, Enter or the space bar opens and shuts
			// the list, and the up and down arrows choose the option before or
			// after the one in force, whether or not the list is open.
			bool IsFocusable() { return true; };
			bool MarksOwnFocus() { return true; };
			bool OnFocusKey(bool up, BYTE key);
			void OnDraw();

			// The list an open combo box hangs below itself, which is an overlay:
			// it covers whatever is laid out under the box, which the box's own
			// OnDraw() cannot do, being drawn before its neighbours.
			void DrawOpenList();
			Hook* OverlayHook() { return this; };
			bool OverlayContains(unsigned int x, unsigned int y);
			void DrawOverlay() { DrawOpenList(); };
			void DismissOverlay() { SetOpen(false); };

			//The closed box, which is exactly what it draws now that it reports its
			//own height honestly.
			bool InHook(unsigned int nx, unsigned int ny) { return nx >= GetX() && ny >= GetY() && nx < GetX() + GetXSize() && ny < GetY() + GetYSize(); };

			//Where the list hangs, and how far down it reaches. One place, so the
			//drawing and the clicking cannot disagree about where an option is.
			//Below the box, or above it where the screen has no room below.
			//As wide as the box, or as its longest option where the box is narrower,
			//and moved left where that would run off the screen.
			unsigned int GetListWidth();
			unsigned int GetListX();
			unsigned int GetListHeight() { return HeaderHeight() + RowsHeight(); };
			unsigned int GetListY();
	};
};
