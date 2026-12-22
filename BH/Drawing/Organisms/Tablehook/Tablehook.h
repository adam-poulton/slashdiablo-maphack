#pragma once

#include <functional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
#include "../../Hook.h"
#include "../../Atoms/Icons/Icons.h"
#include "../../Layout/FlexSolver.h"
#include "TableRows.h"

namespace Drawing {
	// One column of a Tablehook: its heading, how it shares the table's width,
	// and how what is in it is set.
	//
	// A column is never drawn narrower than its least, nor than its heading, so
	// a least of 0 is a column as wide as its heading. What the columns do not
	// need between them goes to those with a weight, in proportion to it, so a
	// column with none keeps the width of what it holds and the ones made of
	// words take the rest.
	//
	// Described by what is added to a plain one: a column of words is
	// TableColumn("Rolls on", 120, 2).Wrapping(), and one of figures
	// TableColumn("Level", 40).Aligned(Right).Sorting().
	struct TableColumn {
		std::string header;
		unsigned int least;
		unsigned int weight;
		TextColor color;
		int align;		// None, Center or Right: where its heading and its cells stand in it
		bool sorts;		// whether a click on its heading sorts the rows by it
		bool wraps;		// whether a line too long for it goes on to the next, or is cut short
		unsigned int most;	// the lines one goes on for before it is cut short, 0 for any number

		TableColumn(const std::string& header, unsigned int least, unsigned int weight = 0,
				TextColor color = Tokens::Text::Body) :
			header(header), least(least), weight(weight), color(color), align(None), sorts(false),
			wraps(false), most(0) {};

		TableColumn Aligned(int where) const { TableColumn column = *this; column.align = where; return column; };
		TableColumn Sorting() const { TableColumn column = *this; column.sorts = true; return column; };
		TableColumn Wrapping(unsigned int lines = 0) const {
			TableColumn column = *this;
			column.wraps = true;
			column.most = lines;
			return column;
		};
	};

	// One cell of a row: a line of words, or several lines one under another.
	//
	// A cell can name its own colour, where what it says is read by its colour
	// as an item's rarity is, and takes its column's otherwise. One that says a
	// number is sorted by the number. One that is Marked() draws a mark from
	// Icons in place of its words, which are still what it is sorted by: a tick
	// down a column that is yes or no. One that is Ticked() is a tick box, which
	// is clicked apart from the rest of its row, or with Fixed() only says how it is
	// set. Its column is CHECK_BOX_SIZE wide at the least.
	struct TableCell {
		std::vector<std::string> lines;
		TextColor color;	// Disabled for the column's
		bool numbered;
		int number;
		int mark;			// an Icons::Kind, or -1 for the words
		int tick;			// -1 for no box, 0 for an empty one, 1 for a ticked one
		bool fixed;			// whether the box does not answer

		TableCell() : color(Disabled), numbered(false), number(0), mark(-1), tick(-1),
			fixed(false) {};
		TableCell(const char* text) : TableCell(std::string(text)) {};
		TableCell(const std::string& text) : TableCell() {
			if (!text.empty())
				lines.push_back(text);
		};
		TableCell(const std::vector<std::string>& lines) : TableCell() { this->lines = lines; };

		TableCell Colored(TextColor in) const { TableCell cell = *this; cell.color = in; return cell; };
		TableCell Numbered(int by) const {
			TableCell cell = *this;
			cell.numbered = true;
			cell.number = by;
			return cell;
		};
		TableCell Marked(int icon) const { TableCell cell = *this; cell.mark = icon; return cell; };
		TableCell Ticked(bool on) const { TableCell cell = *this; cell.tick = on ? 1 : 0; return cell; };
		TableCell Fixed(bool is = true) const { TableCell cell = *this; cell.fixed = is; return cell; };
	};

	typedef std::vector<TableCell> TableRow;
	typedef TableRows::Section TableSection;

	// Rows of cells under headings, for what is read across as well as down:
	// several things said of each of many, to be compared with one another.
	//
	// It differs from a Listhook in what a row is. A list's row is one line that
	// is picked, and what does not fit its column is cut. A table's row is read:
	// a cell too long for its column goes on to further lines, a cell can hold
	// several lines of its own, and the row is as tall as its tallest cell, with
	// a rule under it so that it is still read as one row. A click on a heading
	// sorts the rows by that column, upwards, then downwards, then as they were
	// given.
	//
	// The rows can be in sections, each under a heading of its own across the
	// table, drawn as GroupStyle draws a heading that folds. A click on one
	// folds its rows away and opens them again. A fold is remembered against
	// what the heading says, so it outlives the rows being given again. Sorting
	// orders the rows of each section and leaves the sections where they are.
	//
	// A table whose rows are picked as well as read, with what is picked
	// described beside it, says so with SetSelects().
	//
	// A line, which is a row or a section's heading, is the unit of scrolling,
	// as a row is in a Scrollhook: nothing can be clipped, so only the lines
	// that are whole are drawn. The scrollbar's gutter is kept clear whether or
	// not there is anything to scroll.
	//
	// Rows are numbered as they were given to SetRows() wherever one is reported,
	// however the table is sorted or folded. A heading is not a row and has no
	// number.
	//
	// SetColumns(), SetRows() and SetSize() measure text, so they are called from
	// the draw thread.
	class Tablehook : public Hook {
		private:
			std::vector<TableColumn> columns;
			std::vector<Flex::Span> spans;		// where each column went, from the table's left
			std::vector<TableRow> rows;			// as given
			std::vector<TableSection> sections;	// as given, none for a table without

			// Each row's cells as they are drawn: their lines wrapped or cut to the
			// column, and how tall that makes the row. Parallel to rows.
			std::vector<std::vector<std::vector<std::string>>> laid;
			std::vector<unsigned int> rowHeights;

			// The lines in the order they are read in, and how tall each of those
			// is: what is scrolled through.
			std::vector<TableRows::Line> lines;
			std::vector<unsigned int> heights;

			// The sections folded, by what their headings say.
			std::set<std::string> folded;
			bool foldingSuspended;		// drawn open, without the folds being forgotten

			TableRows::Sort sort;
			unsigned int xSize, ySize;
			unsigned int scrollTop;		// the first line shown, as a place among the lines

			bool selects;
			TableRows::Line selected;	// the row picked, or the heading the keyboard is on

			bool hasRowAction;
			bool rowActionOffered;
			Icons::Kind rowActionIcon;
			std::function<void(int)> onRowAction;

			bool draggingThumb;
			int thumbGrabOffset;
			int pressedHeader;			// the column whose heading the button went down on, or -1
			bool pressedBody;			// whether it went down among the lines
			TableRows::Line pressedLine;	// the line it went down on, or none
			bool pressedAction;			// whether it went down on the row's action
			int pressedTick;			// the row whose tick box it went down on, or -1
			std::function<void(int)> onRowClicked;
			std::function<void(int)> onTicked;
			std::string emptyText;

			// How wide each piece of text measured, since the same words are laid
			// again whenever the table is resized, sorted or given its rows.
			std::unordered_map<std::string, unsigned int> measured;
			unsigned int Measure(const std::string& text);

			unsigned int Least(const TableColumn& column);
			void LayColumns();
			void LayRow(unsigned int row);
			void LayRows();
			void Order();
			void ClampScroll();

			// How far in the columns start, past a section's marker, and what
			// they leave at the far end for the row's action.
			unsigned int SectionIndent();
			unsigned int TrailingWidth();

			bool IsFolded(unsigned int section);
			void SetFolded(unsigned int section, bool fold);
			bool LiftsRows() { return selects || onRowClicked; };

			// Puts the line picked where it is whole on screen.
			void RevealSelected();
			void MoveSelection(int delta);
			bool InRowAction(unsigned int x, unsigned int y);

			unsigned int HeaderHeight();
			unsigned int BodyHeight();
			unsigned int ContentWidth();
			unsigned int VisibleRows();

			// The column whose heading a point is on, where that column sorts,
			// and the place among the lines of the one a point is on. -1 for
			// neither.
			int HeaderAt(unsigned int x, unsigned int y);
			int PlaceAt(unsigned int x, unsigned int y);

			// The row whose tick box a point is on, where it answers, or -1.
			int TickAt(unsigned int x, unsigned int y);
			bool HasTick(int row);

			unsigned int ThumbHeight();
			unsigned int ThumbTop();
			bool InScrollbar(unsigned int x, unsigned int y);
			void DragThumbTo(unsigned int mouseY);

			void DrawEmpty();
			void DrawHeader(int hovered);
			void DrawCell(unsigned int row, unsigned int column, unsigned int y, bool lit, bool chosen);
			void DrawHeading(unsigned int section, unsigned int y, bool lit);

		public:
			Tablehook(HookVisibility visibility, unsigned int x, unsigned int y, unsigned int xSize,
				unsigned int ySize);
			Tablehook(HookGroup* group, unsigned int x, unsigned int y, unsigned int xSize,
				unsigned int ySize);

			// How wide a table draws some words, for a column made as wide as the
			// widest thing it will ever hold. Measures text, so from the draw
			// thread.
			static unsigned int WidthOf(const std::string& text);

			unsigned int GetXSize() { return xSize; };
			unsigned int GetYSize() { return ySize; };
			void SetSize(unsigned int newXSize, unsigned int newYSize);

			// As big as the room it is given, and never narrower than its columns
			// at their least, which measures their headings: from the draw thread.
			unsigned int GetNaturalXSize() { return 0; };
			unsigned int GetNaturalYSize() { return 0; };
			unsigned int GetMinXSize();
			void Resize(unsigned int width, unsigned int height) {
				if (width != xSize || height != ySize)
					SetSize(width, height);
			};

			void SetColumns(const std::vector<TableColumn>& newColumns);

			// The view stays where it is, as near as the new rows allow, and the
			// column the table is sorted by sorts them. Nothing is picked
			// afterwards, the rows no longer being what they were. With sections,
			// each heads the rows from its first to the next section's.
			void SetRows(const std::vector<TableRow>& newRows,
				const std::vector<TableSection>& newSections = std::vector<TableSection>());
			unsigned int GetRowCount() { return (unsigned int)rows.size(); };
			unsigned int GetSectionCount() { return (unsigned int)sections.size(); };

			// Folds every section there is. A click on a heading folds and opens
			// the one section.
			void FoldAll();

			// Draws every section open, without forgetting which are folded: for a
			// search, which has to show what it found whatever was folded. The
			// headings then have no marker and do not fold.
			bool IsFoldingSuspended() { return foldingSuspended; };
			void SetFoldingSuspended(bool suspend);

			// Lets a row be picked: by a click, which lets go of it again on the
			// row picked, or on the room under the last row, and by the arrows,
			// Page Up and Down, Home and End. The row picked has a band behind it
			// and the accent down its near edge. The keyboard can rest on a
			// heading as well, where the left arrow folds it and the right arrow
			// opens it, or steps into one that is open. The left arrow on a row
			// goes to its heading.
			void SetSelects(bool picks) { Lock(); selects = picks; Unlock(); };

			// The row picked, -1 for none and while the keyboard is on a heading.
			// Naming a row that is folded away picks its heading.
			int GetSelectedRow() { return selected.row; };
			void SetSelectedRow(int row);
			void ClearSelection() { SetSelectedRow(-1); };

			// Picks the first row down the table as it is sorted and folded, or
			// its first heading where every section is folded.
			void SelectFirstRow();

			// The row under the mouse, or -1 where it is over none, or over
			// something drawn in front of the table.
			int GetHoveredRow();

			// A mark at the end of the row picked that does one thing to it. Not
			// offered while there is a reason it cannot be done. Enter does it
			// too, in a table that does nothing else on a click.
			void SetRowAction(Icons::Kind icon, std::function<void(int)> handler);
			void SetRowActionOffered(bool offered) { Lock(); rowActionOffered = offered; Unlock(); };

			// What to do when a row's tick box is clicked, told which row. The box is
			// left as it is: what ticking means, and whether it is ticked, is the
			// caller's, who answers with SetRowTicked(). A click on a box neither
			// picks its row nor clicks it.
			void SetOnTicked(std::function<void(int)> handler) { Lock(); onTicked = handler; Unlock(); };

			// Ticks or clears a row's box where it has one, leaving the rows, the view
			// and what is picked as they are.
			void SetRowTicked(int row, bool on);

			// Does what a click on the box of the row picked does, as the space bar
			// does with the keyboard on the table. False where there is no such box.
			bool TickSelected();

			// What is said in the middle of the table while it has no rows, so
			// that a search leaving nothing does not leave headings over a blank.
			void SetEmptyText(const std::string& text) { Lock(); emptyText = text; Unlock(); };

			// The column the rows are sorted by, which a click on a heading
			// changes, and -1 for the order they were given in.
			TableRows::Sort GetSort() { return sort; };
			void SetSort(const TableRows::Sort& by);

			// Scrolling, counted in lines as they are read, which are the rows of
			// a table without sections. One past the last shown is what
			// GetLastVisibleRow() answers, so the two say "3 - 9".
			unsigned int GetFirstVisibleRow() { return scrollTop; };
			unsigned int GetLastVisibleRow();
			unsigned int GetMaxScrollTop();
			void SetScrollTop(unsigned int row);
			void Scroll(int rowDelta);

			// What to do when a row is clicked, told which as it was numbered when
			// given. Rows lift under the mouse only once this is set: a table that
			// is only read does not offer to be clicked.
			void SetOnRowClicked(std::function<void(int)> handler) { Lock(); onRowClicked = handler; Unlock(); };

			// A stop for the Tab key. With the keyboard on it the arrows, Page Up
			// and Down, Home and End scroll it, or move what is picked in a table
			// that selects, where Enter and Space do what a click on the line
			// would, or Space ticks the row's box where it has one. ScrollKey() and
			// SelectKey() are the same, without Enter and Space, for a panel that
			// drives its table from wherever the keyboard is.
			bool IsFocusable() { return true; };
			bool OnFocusKey(bool up, BYTE key);
			bool ScrollKey(bool up, BYTE key);
			bool SelectKey(bool up, BYTE key);

			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
			bool OnMouseWheel(int notches, unsigned int x, unsigned int y);
			void OnDraw();
	};
};
