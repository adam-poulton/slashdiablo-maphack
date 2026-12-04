#pragma once
#include <string>
#include <vector>
#include "../Hook.h"
#include "../Molecules/Inputhook/Inputhook.h"
#include "MenuPlace.h"

namespace Drawing {
	// The space round the search box, and how many options are in view at once.
	#define SUBMENU_PADDING		::Drawing::Tokens::Space::XS
	#define SUBMENU_ROWS		10

	// The least and the most a submenu is wide.
	#define SUBMENU_MIN_WIDTH	140
	#define SUBMENU_MAX_WIDTH	220

	// How many pixels of the menu it lies over, so that the edges they share are
	// one line and the mouse crosses from one to the other without a gap.
	#define SUBMENU_LAP			1

	// What a row of a menu opens beside it: a search box with the caret in it, and
	// the options under that its text leaves. The arrows move down and up them.
	//
	// The menu owns it, opens and closes it, and passes on the input that reaches
	// the menu first. It keeps the size it opened at whatever the search leaves,
	// so nothing moves out from under the mouse while a name is being typed.
	class Submenu : public HookGroup {
		private:
			Inputhook* search;
			std::vector<std::string> options, labels;	// as given, and cut to fit
			std::string noneText;		// said where the search leaves nothing
			std::string needle;			// the search the rows were last found for
			std::vector<unsigned int> found;	// what is listed, as indices into options
			HookVisibility screen;
			bool open;
			unsigned int x, y, width, rows;		// rows is how many it has room for
			unsigned int first;			// the place in found at the top
			int pressed;				// the place the mouse went down on, or -1
			int keyed;					// the place the arrows are on, or -1
			bool pressedSearch, dragging;
			int grabOffset;

			void Find();
			unsigned int ListTop() const;
			unsigned int ListHeight() const;
			unsigned int MaxFirst() const;
			bool Scrolls() const { return MaxFirst() > 0; };
			unsigned int BarLeft() const;
			unsigned int ThumbHeight() const;
			unsigned int ThumbTop() const;
			bool InBar(unsigned int atX, unsigned int atY) const;
			int PlaceAt(unsigned int atX, unsigned int atY) const;
			void ScrollTo(int place);
			void StepKeyed(int step);

		public:
			Submenu(HookVisibility screen);
			~Submenu();

			// Beside the menu, in line with the row that opens it. Measures text,
			// so from the draw thread.
			void Open(const MenuPlace::Rect& menu, unsigned int rowTop,
				const std::vector<std::string>& choices, const std::string& searchHint,
				const std::string& none);

			// Gives up the caret and forgets what was searched for.
			void Close();

			// Each says which option the input picked, or -1.
			int LeftClick(bool up, unsigned int atX, unsigned int atY);
			int Key(bool up, BYTE key, LPARAM lParam);
			void Wheel(int notches);

			// Whether the caret is at the start of a search with nothing in it, so
			// that the left arrow is free to leave by.
			bool IsSearchEmpty() { return search->GetText().empty(); };

			// Whether a press on it has not been let go of.
			bool IsHeld() const { return pressedSearch || dragging || pressed >= 0; };

			bool Contains(unsigned int atX, unsigned int atY);
			void Draw();

			unsigned int GetX() { return x; };
			unsigned int GetY() { return y; };
			unsigned int GetXSize() { return width; };
			unsigned int GetYSize();
			bool IsActive() { return open; };
			HookVisibility GetVisibility() { return screen; };
			HookGroup* GetWindow() { return NULL; };
	};
};
