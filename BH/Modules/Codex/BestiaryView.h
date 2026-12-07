#pragma once
#include <functional>
#include <string>
#include <vector>
#include <Windows.h>
#include "../../Catalogue/Bestiary.h"
#include "../../Drawing.h"

// What the Monsters and Areas panels of the codex draw alike: the six elements
// as columns, a figure in one of them, the difficulty the figures are for, and
// the page each writes about the row in hand.
namespace BestiaryView {
	// The elements as a column is headed, no wider than the figures under it.
	// A heading is in its element's colour, which is what tells two letters
	// apart at a glance.
	extern const char* const ElementHeads[Bestiary::ElementCount];

	TextColor ElementColor(Bestiary::Element element);

	// What each kind of monster is listed under.
	extern const char* const KindHeadings[Bestiary::KindCount];

	// A monster with a name of its own is named in the colour the game names it
	// in over its head.
	TextColor NameColor(const Bestiary::Monster& monster);

	struct Cell {
		std::string text;
		TextColor color;
	};

	// A resistance: in its element's colour where nothing of the element gets
	// through, and read second where there is none.
	Cell ResistCell(int resist, Bestiary::Element element);

	// How many kinds of monster nothing of the element gets through: in the
	// element's colour where there are any.
	Cell ImmuneCell(int count, Bestiary::Element element);

	// How wide a column of either is, to hold its heading and any figure the
	// book has for it. Measures text, so call them from the thread that draws.
	unsigned int ResistColumnWidth();
	unsigned int ImmuneColumnWidth();
	unsigned int TextWidth(const std::string& text);

	// A column of a list under an element's heading.
	Drawing::ListColumn ElementColumn(Bestiary::Element element, unsigned int width,
		unsigned int gap);

	// The difficulty the figures are for, as a control at the start of a toolbar.
	Drawing::Segmentedhook* AddDifficulty(Drawing::Flexhook* toolbar, unsigned int* difficulty);

	// The keys that move a list's selection and fold its groups. True where the
	// key was one of them.
	bool ListKey(Drawing::Listhook* list, bool up, BYTE key);

	// Selects a row and unfolds the group it is under, so that it is on show.
	void Reveal(Drawing::Listhook* list, int row);

	// The pointer where a link left it. A row it is over then is one the page
	// happened to put there and not one that was pointed at, so the row the link
	// chose is described until the pointer moves.
	class RestingPointer {
		private:
			int x, y;
			bool resting;

		public:
			RestingPointer() : x(0), y(0), resting(false) {};
			void Rest();
			bool IsResting();
	};

	// Six columns of figures, each given by where it ends.
	struct ElementColumns {
		unsigned int right[Bestiary::ElementCount];
		unsigned int left;		// where the first of them starts
	};

	// Writes the docked pane a row at a time, down from the top.
	class Page {
		private:
			Drawing::Scrollhook* pane;
			unsigned int width;

			Drawing::Texthook* Put(unsigned int row, unsigned int x, const std::string& text,
				TextColor color);

		public:
			// The pitch of lines that are read, and of rows that hold a figure or a
			// link.
			static const unsigned int LineHeight = 12;
			static const unsigned int RowHeight = 14;

			Page(Drawing::Scrollhook* pane, unsigned int width) : pane(pane), width(width) {};

			unsigned int Width() const { return width; }

			// The monster standing, in the middle of the pane and cut to it. Nothing
			// where its files cannot be read.
			void Picture(const Drawing::Sprite::Look& look);

			// Lines in the middle of the pane, as many as the text wraps to.
			void Centred(const std::string& text, TextColor color);

			// Two pieces of text as one line in the middle of the pane, the second
			// of them a link. Cut short where the pane is narrower than both.
			void CentredLink(const std::string& before, const std::string& link,
				std::function<void()> onClick);

			void Gap(unsigned int height);

			// A row to put text in, and its number.
			unsigned int Row();

			// Text from x, cut to the room where one is given.
			Drawing::Texthook* Left(unsigned int row, unsigned int x, const std::string& text,
				TextColor color, unsigned int room = 0);

			// Text ending at a column.
			Drawing::Texthook* Right(unsigned int row, unsigned int right, const std::string& text,
				TextColor color);

			// Text that is clicked, from x and cut to the room.
			Drawing::Texthook* Link(unsigned int row, unsigned int x, const std::string& text,
				unsigned int room, std::function<void()> onClick);

			// A name at the left of a row and what it comes to at the right.
			void Fact(const std::string& label, const std::string& value);

			// The six resistances under the elements' names in full, three to a
			// side. It is where the columns' short headings are spelt out.
			void ResistFacts(const int* resists);

			// Six columns of the width given at the right of the pane, which
			// leaves the rest of a row for a name.
			ElementColumns Columns(unsigned int columnWidth) const;

			void ElementHeadings(unsigned int row, const ElementColumns& columns);
			void Resists(unsigned int row, const ElementColumns& columns, const int* resists);
			void Immunities(unsigned int row, const ElementColumns& columns, const int* counts);
	};
}
