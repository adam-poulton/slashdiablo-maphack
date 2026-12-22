#pragma once
#include <string>
#include <utility>
#include <vector>
#include "../../Drawing/Hook.h"

namespace Drawing {
	class Flexhook;
	class Fold;
	class MapIconhook;
	class Scrollhook;
}

// A page of a form that scrolls: rows one under another in a box, which shows
// as many of them as it has room for.
//
// Whoever owns the page makes every row it might show once, and each time what
// is shown changes says which of them are, in order. A row is as tall as its
// contents come to in the page's width, so one that wraps on to a second line
// in a narrow page is given the room for it.
//
// The rows are given again only when what there is to show has changed, which
// the owner says with a key: the box switches what is in it on and off as it
// scrolls, and a row laid out afresh every frame would be switched off under a
// click. A part of the page that is opening or shutting is the exception, and has
// them given again each frame until it is there.
class FormPage {
	private:
		Drawing::Scrollhook* box;
		std::vector<Drawing::Hook*> made;		// every row and editor of the page
		std::vector<Drawing::Hook*> headings;	// the rows among them that fold a part
		bool readOnly;
		std::vector<std::pair<Drawing::Hook*, unsigned int>> given;	// those shown, and the box's row each starts at
		std::string laidOut;					// what the rows were last given for
		std::vector<Drawing::Hook*> revealed;	// brought into view as the rows are next given

		// A part of the page that folds, as it was last given.
		struct Part {
			Drawing::Fold* fold;
			Drawing::Flexhook* heading;
			unsigned int full;			// how tall it is open
			unsigned int room;			// and how much of that it was given
			bool given;					// among the rows the page shows now
			bool opening;				// followed into view until it is open
		};
		std::vector<Part> parts;

		// What is being added to a part, which is held until all of it has been
		// and it is known how tall it is: a row, an editor, or a gap.
		struct Held {
			Drawing::Flexhook* row;
			Drawing::MapIconhook* editor;
			unsigned int height;
		};
		std::vector<Held> held;
		int adding;						// the part, or -1 for none

		void Give(Drawing::Flexhook* row, unsigned int height);
		void Give(Drawing::MapIconhook* editor, unsigned int bands);

		FormPage(const FormPage&);
		FormPage& operator=(const FormPage&);

	public:
		// Built on the thread that can measure text, in the tab given.
		explicit FormPage(Drawing::HookGroup* tab);

		// What the rows and editors of the page are built into.
		Drawing::HookGroup* Content();

		// A row of the page, put away until it is given.
		Drawing::Flexhook* MakeRow();

		// The heading of a part that folds, for BeginPart().
		Drawing::Flexhook* MakeHeading(const std::string& text, Drawing::Fold* fold);

		// Takes an editor built into Content() as part of the page.
		void Keep(Drawing::MapIconhook* editor);

		// Destroys a row made here, and everything on it.
		void Destroy(Drawing::Flexhook* row);

		// Whether the page is only to be read: nothing on it answers, but for its
		// headings, and it still scrolls.
		void SetReadOnly(bool only);

		// Shows the page in the room given, or puts it away. True where the rows
		// have to be given again, with Add() and then End(): the key or the
		// width is not what they were last given for.
		bool Place(bool shown, unsigned int x, unsigned int y, unsigned int width,
			unsigned int height, const std::string& key);

		// The width a row is given, and what the page keeps clear beside the
		// rows for its scrollbar.
		unsigned int Width();
		unsigned int Gutter();

		// clear is what the row keeps over and under its line, as the first and
		// the last row of a box do, on top of the height a row has.
		void Add(Drawing::Flexhook* row, unsigned int clear = 0);
		void Add(Drawing::MapIconhook* editor);
		void AddGap(unsigned int height);

		// Adds a part's heading. What is added from here to EndPart() is the part,
		// and is shown as far as its fold has room for.
		void BeginPart(Drawing::Flexhook* heading, Drawing::Fold* fold);
		void EndPart();

		void End();

		// Scrolls a row into view, once the rows are next given. Of several, the
		// last asked for is in view whatever the page has room for, and the rest
		// where they can be with it.
		void Reveal(Drawing::Hook* row) { revealed.push_back(row); };
		void ToTop();
};
