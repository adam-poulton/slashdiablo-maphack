#pragma once

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
#include "../../Hook.h"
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

		TableColumn(const std::string& header, unsigned int least, unsigned int weight = 0,
				TextColor color = Tokens::Text::Body) :
			header(header), least(least), weight(weight), color(color), align(None), sorts(false),
			wraps(false) {};

		TableColumn Aligned(int where) const { TableColumn column = *this; column.align = where; return column; };
		TableColumn Sorting() const { TableColumn column = *this; column.sorts = true; return column; };
		TableColumn Wrapping() const { TableColumn column = *this; column.wraps = true; return column; };
	};

	// One cell of a row: a line of words, or several lines one under another.
	//
	// A cell can name its own colour, where what it says is read by its colour
	// as an item's rarity is, and takes its column's otherwise. One that says a
	// number is sorted by the number. One that is Marked() draws a mark from
	// Icons in place of its words, which are still what it is sorted by: a tick
	// down a column that is yes or no.
	struct TableCell {
		std::vector<std::string> lines;
		TextColor color;	// Disabled for the column's
		bool numbered;
		int number;
		int mark;			// an Icons::Kind, or -1 for the words

		TableCell() : color(Disabled), numbered(false), number(0), mark(-1) {};
		TableCell(const char* text) : TableCell(std::string(text)) {};
		TableCell(const std::string& text) : color(Disabled), numbered(false), number(0), mark(-1) {
			if (!text.empty())
				lines.push_back(text);
		};
		TableCell(const std::vector<std::string>& lines) : lines(lines), color(Disabled),
			numbered(false), number(0), mark(-1) {};

		TableCell Colored(TextColor in) const { TableCell cell = *this; cell.color = in; return cell; };
		TableCell Numbered(int by) const {
			TableCell cell = *this;
			cell.numbered = true;
			cell.number = by;
			return cell;
		};
		TableCell Marked(int icon) const { TableCell cell = *this; cell.mark = icon; return cell; };
	};

	typedef std::vector<TableCell> TableRow;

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
	// A row is the unit of scrolling, as in a Scrollhook: nothing can be clipped,
	// so only the rows that are whole are drawn. The scrollbar's gutter is kept
	// clear whether or not there is anything to scroll.
	//
	// Rows are numbered as they were given to SetRows() wherever one is reported,
	// however the table is sorted.
	//
	// SetColumns(), SetRows() and SetSize() measure text, so they are called from
	// the draw thread.
	class Tablehook : public Hook {
		private:
			std::vector<TableColumn> columns;
			std::vector<Flex::Span> spans;		// where each column went, from the table's left
			std::vector<TableRow> rows;			// as given

			// Each row's cells as they are drawn: their lines wrapped or cut to the
			// column, and how tall that makes the row. Parallel to rows.
			std::vector<std::vector<std::vector<std::string>>> laid;
			std::vector<unsigned int> rowHeights;

			// The rows in the order they are read in, and how tall each of those
			// is: what is scrolled through.
			std::vector<unsigned int> order;
			std::vector<unsigned int> heights;

			TableRows::Sort sort;
			unsigned int xSize, ySize;
			unsigned int scrollTop;		// the first row shown, as a place in the order

			bool draggingThumb;
			int thumbGrabOffset;
			int pressedHeader;			// the column whose heading the button went down on, or -1
			int pressedRow;				// the row it went down on, where rows are clicked, or -1
			std::function<void(int)> onRowClicked;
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

			unsigned int HeaderHeight();
			unsigned int BodyHeight();
			unsigned int ContentWidth();
			unsigned int VisibleRows();

			// The column whose heading a point is on, where that column sorts,
			// and the place in the order of the row a point is on. -1 for neither.
			int HeaderAt(unsigned int x, unsigned int y);
			int PlaceAt(unsigned int x, unsigned int y);

			unsigned int ThumbHeight();
			unsigned int ThumbTop();
			bool InScrollbar(unsigned int x, unsigned int y);
			void DragThumbTo(unsigned int mouseY);

			void DrawEmpty();
			void DrawHeader(int hovered);
			void DrawCell(unsigned int row, unsigned int column, unsigned int y, bool lit);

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
			// column the table is sorted by sorts them.
			void SetRows(const std::vector<TableRow>& newRows);
			unsigned int GetRowCount() { return (unsigned int)rows.size(); };

			// What is said in the middle of the table while it has no rows, so
			// that a search leaving nothing does not leave headings over a blank.
			void SetEmptyText(const std::string& text) { Lock(); emptyText = text; Unlock(); };

			// The column the rows are sorted by, which a click on a heading
			// changes, and -1 for the order they were given in.
			TableRows::Sort GetSort() { return sort; };
			void SetSort(const TableRows::Sort& by);

			// Scrolling, counted in rows as they are read. One past the last
			// shown is what GetLastVisibleRow() answers, so the two say "3 - 9".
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
			// and Down, Home and End scroll it. ScrollKey() is the same for a panel
			// that scrolls its table from wherever the keyboard is.
			bool IsFocusable() { return true; };
			bool OnFocusKey(bool up, BYTE key) { return ScrollKey(up, key); };
			bool ScrollKey(bool up, BYTE key);

			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
			bool OnMouseWheel(int notches, unsigned int x, unsigned int y);
			void OnDraw();
	};
};
