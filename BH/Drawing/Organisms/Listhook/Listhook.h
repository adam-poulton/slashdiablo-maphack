#pragma once

#include <list>
#include <set>
#include <string>
#include <vector>
#include "../../Overlay.h"
#include "../../RowCarry.h"
#include "../../Atoms/Icons/Icons.h"
#include "../../Atoms/Texthook/Texthook.h"

namespace Drawing {
	// One column of a Listhook, described by how it should share the list's width
	// rather than by where it lands in pixels. The list works the pixels out from
	// its own width, so a list keeps its proportions when the panel it sits in is
	// resized and no caller has to restate a layout it cannot see.
	//
	// Columns are laid out left to right. Each takes gap pixels of clear space,
	// then minWidth, and then a share of whatever room is left over in proportion
	// to weight. A column with no weight stays at minWidth however wide the list
	// gets; a column with weight and no minWidth is purely proportional. Text
	// that does not fit the width a column ends up with is cut with an ellipsis.
	//
	// An empty header leaves the column unlabelled, and a header on no column at
	// all leaves the header row out entirely.
	//
	// hoverColor left as Disabled means the column doesn't react to the mouse;
	// set it to make the column read as something you can click. It is also the
	// colour the column takes on the selected row, so the selection and the
	// mouse lift a row the same way.
	//
	// flow makes the column start where the cell before it ended rather than at a
	// column of its own, so two cells read as one line in two colours. A flowing
	// column, and the column a flow runs on from, are laid out against the rest of
	// the line rather than against a share of it: nothing is cut until the line as
	// a whole runs out, and it is the far end of the line that is cut. minWidth
	// and weight say nothing about a flowing column, and neither does a header,
	// there being no column there to head. The first column cannot flow, having
	// nothing to flow from.
	struct ListColumn {
		std::string header;
		unsigned int minWidth;
		unsigned int weight;
		unsigned int gap;
		TextColor color;
		TextColor hoverColor;

		// The heading's colour, where it is not the list's: for a heading that
		// is read by its colour as much as by its letters.
		TextColor headerColor;
		bool flow;

		// Draws what the column's cells say as badges: a word on a fill of its
		// own, small, for something said about the row rather than read off it.
		bool badge;

		// Whether the column goes along on the copy of a row that is carried. Off
		// for one at the end of a row that only explains it.
		bool carried;

		ListColumn() : minWidth(0), weight(0), gap(0), color(Tokens::Text::Body),
			hoverColor(Disabled), headerColor(Disabled), flow(false), badge(false), carried(true) {};
		ListColumn(std::string header, unsigned int minWidth, unsigned int weight,
				unsigned int gap, TextColor color, TextColor hoverColor = Disabled,
				bool flow = false) :
			header(header), minWidth(minWidth), weight(weight), gap(gap),
			color(color), hoverColor(hoverColor), headerColor(Disabled), flow(flow), badge(false),
			carried(true) {};
	};

	// One row of a Listhook. A group row is a heading over the rows that follow:
	// drawn across the full width from the left edge rather than inside the
	// columns, with the rows under it indented, and folding them away when clicked.
	//
	// A heading's first cell is its identity as well as its label - it is what the
	// list remembers a fold against, so folding survives the rows being pushed
	// again for a new filter. Its other cells are ignored.
	//
	// A row can name a cell's colour itself, where what the cell says varies from
	// row to row in a way the column cannot: an item's rarity, say. A colour left
	// Disabled, or a cell past the end of colors, takes its column's colour as
	// usual. Either way the column's hover colour goes over the top, so a row
	// still lifts under the mouse the way every other list's rows do.
	//
	// Colours are set as a member rather than passed to a constructor of their
	// own: a braced list initialises a bool as readily as a vector, so a second
	// two argument constructor could not be told from the grouping one.
	//
	// A row can carry a tick box, for a list things are picked from more than one
	// at a time. The box is drawn where the row's first cell starts, so a list of
	// such rows gives that cell nothing to say and a column wide enough for the
	// box. What ticking means is the caller's, as what a click means is.
	struct ListRow {
		std::vector<std::string> cells;
		std::vector<TextColor> colors;
		bool group;
		int check;		// -1 for no box, 0 for an empty one, 1 for a ticked one

		ListRow() : group(false), check(-1) {};
		ListRow(const std::vector<std::string>& cells, bool group = false) :
			cells(cells), group(group), check(-1) {};
	};

	class Listhook;

	// A row carried by the mouse and let go of: which it was, and where it was let
	// go. The place is counted as it is once the row has landed.
	struct ListDrop {
		int row;
		Listhook* to;
		unsigned int at;
	};

	// A scrollable, column oriented list of text rows. The caller supplies the
	// column proportions and the rows; the list works out the column pixels, how
	// many rows fit, cuts cells that are too wide for their column, draws the
	// header, and draws a scrollbar in its right hand gutter once there is more
	// than one screenful.
	//
	// Nothing about the list is fixed to a particular size. Everything that
	// depends on how big it is - column widths, how many rows are visible, the
	// scrollbar, how far it can scroll - is derived from xSize and ySize at the
	// point it is asked for, so resizing is just SetSize() and the rest follows.
	//
	// Columns are laid out inside GetContentWidth() rather than the full width,
	// so the gutter is left clear whether or not the scrollbar is showing and
	// the rows don't shift about as the list is filtered.
	//
	// SetColumns()/SetRows()/SetFont()/SetSize() measure text with the game's
	// font routines, so call them from the draw thread (a module's OnDraw).
	class Listhook : public Hook, public Overlay {
		public:
			// What a row let go of over the list does.
			enum Drops {
				DropsNothing,
				DropsInOrder,	// lands between the rows, where a line is drawn
				DropsAnywhere	// lands in the list, whose order is not the user's
			};

			// How far in a row starts, clear of the accent down the selected one,
			// in a list with neither handles nor headings to set its rows in.
			static const unsigned int RowInset = Tokens::Space::XS;

		private:
			// Where a column ended up once its share of the width was resolved.
			// Parallel to columns.
			struct ColumnLayout {
				unsigned int x;
				unsigned int width;

				ColumnLayout() : x(0), width(0) {};
				ColumnLayout(unsigned int x, unsigned int width) : x(x), width(width) {};
			};

			std::vector<ListColumn> columns;				// as supplied
			std::vector<ColumnLayout> layout;				// resolved to pixels
			std::vector<ListRow> rows;						// as supplied
			std::vector<std::vector<std::string>> fitted;	// cut to column widths

			// Where each cell was drawn, parallel to fitted. Held per row rather
			// than per column because a flowing column lands wherever the cell
			// before it happened to end, which is a different place on every row.
			std::vector<std::vector<unsigned int>> cellX;

			// Where each heading's row count lands, following its label's width.
			std::vector<unsigned int> groupCountX;

			// Which rows are on screen, as ascending indices into rows. Folding
			// only touches this, so rows stays whole.
			std::vector<unsigned int> shown;

			// Folded headings, by label rather than by row, so a fold outlives the
			// row numbers it was made against.
			std::set<std::string> folded;
			bool foldingSuspended;	// draw unfolded, without forgetting the folds
			unsigned int xSize, ySize;
			unsigned int font;
			unsigned int rowPadding;	// clear space a row keeps past its text
			unsigned int scrollTop;	// row drawn at the top of the list
			TextColor headerColor;
			TextColor groupColor;
			TextColor groupHoverColor;
			unsigned int groupIndent;	// rows under a group, in from its text
			bool hasGroups;				// whether anything is indented at all

			// Whether the list draws its own panel behind its rows, for a list
			// that hangs over something rather than sitting inside a frame that
			// was already there.
			bool floating;

			int selectedRow;	// -1 when nothing is selected

			// What to do about a row clicked. Rows are reported rather than acted
			// on because a list does not know what clicking one of its rows is
			// supposed to mean.
			std::function<void(int)> onRowClicked, onRowRightClicked;

			// The row being carried, of which there is one at most on the screen.
			struct Carry {
				Listhook* from;			// NULL for none
				int row;
				Listhook* to;			// NULL while it is over nowhere it could land
				unsigned int gap;		// of a list in order, as ListDrag counts them
				int grabX, grabY;		// from the copy's corner to the mouse
				RowCarry::Copy copy;
				unsigned long long scrolledAt;

				// When it was let go of, or 0. The row is still drawn as a placeholder
				// until the lists are given their new rows.
				unsigned long long landedAt;
			};
			static Carry carry;

			Drops drops;
			std::vector<Listhook*> dropsTo;
			std::function<void(const ListDrop&)> onRowDropped;
			int pressedRow;			// held by the mouse, and carried once it moves
			int pressX, pressY;
			bool carried;			// the press now held has been a carry

			bool hasRowAction;
			bool rowActionOffered;
			Icons::Kind rowActionIcon;
			std::function<void(int)> onRowAction;
			bool pressedAction;

			bool IsCarrying() { return carry.from == this; };
			bool IsCarryHeld() { return IsCarrying() && !carry.landedAt; };
			void StartCarry();
			void FollowCarry();
			static void EndCarry();

			// Where the carried row would land in this list, and whether that is
			// anywhere but where it is.
			unsigned int LandingPlace();
			bool WouldMove();
			void DrawLanding();

			// How wide the copy of a row is over no list that would take it: from its
			// handle, not the indent ahead of it, to after the last thing on it.
			unsigned int CopyWidth(unsigned int row);

			// What is on a row, from its handle to its last cell, with x where the
			// list's left edge would be. One in hand is cut at the end given, for a
			// copy over a list narrower than what is on it.
			enum RowLook { RowAtRest, RowLit, RowLeftBehind, RowInHand };
			void DrawRow(unsigned int row, unsigned int x, unsigned int y, RowLook look,
				unsigned int end = 0);

			// What the columns do not get of the list's width: the handles or the
			// inset ahead of them and the row's action after them.
			unsigned int LeadingWidth();
			unsigned int TrailingWidth();
			unsigned int RowIndent();	// of a row in a list with headings
			bool InRowAction(unsigned int x, unsigned int y);
			unsigned int RowRight();

			bool draggingThumb;	// scrollbar thumb held by the mouse
			int thumbGrabOffset;	// where in the thumb it was grabbed, in pixels

			// Resolves the column proportions against the current width, then
			// refits the cells to what came out. Assumes the lock is held.
			void Layout();
			void FitRows();
			std::string FitCell(const std::string& text, unsigned int width);

			// Everything that folds or unfolds ends in AfterFold(), which puts the
			// selection and the view back onto rows that still exist. Assume the
			// lock is held.
			void RebuildShown();
			void AfterFold();

			// The three parts a heading is drawn from, and where they go. Assume
			// the lock is held.
			bool HasGroupMarker(unsigned int row);
			std::string GroupLabel(unsigned int row);
			std::string GroupCount(unsigned int row);
			unsigned int GroupLabelX();
			unsigned int GroupRowCount(unsigned int row);
			bool IsFolded(unsigned int row);

			// ShownPosition() is -1 for a folded row; PositionAtOrAfter() gives
			// where it would sit, so a folded row still resolves to somewhere.
			// Assume the lock is held.
			int ShownPosition(int row);
			int PositionAtOrAfter(int row);

			// Pulls the view back when it starts past the last full screenful,
			// which anything changing how many rows are visible can cause.
			// Assumes the lock is held.
			void ClampScroll();

			// Nudges the view just far enough for the selection to be on screen.
			// Assumes the lock is already held.
			void ScrollSelectionIntoView();

			// Scrollbar geometry, shared by drawing, hit testing and dragging so
			// the bar the user grabs is exactly the one they can see.
			unsigned int ScrollTrackTop() { return GetY() + GetHeaderHeight(); };
			unsigned int ScrollTrackHeight() { return GetVisibleRows() * GetRowHeight(); };
			unsigned int ScrollThumbHeight();
			unsigned int ScrollThumbTop();
			bool InScrollbar(unsigned int x, unsigned int y);
			void DragThumbTo(unsigned int mouseY);

		public:
			Listhook(HookVisibility visibility, unsigned int x, unsigned int y, unsigned int xSize, unsigned int ySize);
			Listhook(HookGroup* group, unsigned int x, unsigned int y, unsigned int xSize, unsigned int ySize);

			// Resizing relays the columns out and brings the view back into
			// range. Prefer SetSize() when both change, so the list is only
			// measured once.
			~Listhook();

			unsigned int GetXSize() { return xSize; };
			void SetXSize(unsigned int newXSize) { SetSize(newXSize, ySize); };

			unsigned int GetYSize() { return ySize; };
			void SetYSize(unsigned int newYSize) { SetSize(xSize, newYSize); };

			void SetSize(unsigned int newXSize, unsigned int newYSize);

			// As big as the room it is given, with no size of its own to ask for.
			unsigned int GetNaturalXSize() { return 0; };
			unsigned int GetNaturalYSize() { return 0; };
			void Resize(unsigned int width, unsigned int height) {
				if (width != xSize || height != ySize)
					SetSize(width, height);
			};

			unsigned int GetFont() { return font; };
			void SetFont(unsigned int newFont);

			// How much taller a row is than its text, which is centred in it. The
			// least there is suits rows of text read down a column; rows holding a
			// tick box want enough that one box does not sit against the next.
			unsigned int GetRowPadding() { return rowPadding; };
			void SetRowPadding(unsigned int padding);

			// Ticks or clears a row's box where it has one, leaving the rows, the
			// view and the selection as they are.
			void SetRowCheck(int row, bool checked);

			TextColor GetHeaderColor() { return headerColor; };
			void SetHeaderColor(TextColor newColor) { Lock(); headerColor = newColor; Unlock(); };

			// The indent is only taken out of the width once the list holds a
			// group row, so an ungrouped list is laid out as it always was.
			TextColor GetGroupColor() { return groupColor; };
			void SetGroupColor(TextColor newColor) { Lock(); groupColor = newColor; Unlock(); };
			TextColor GetGroupHoverColor() { return groupHoverColor; };
			void SetGroupHoverColor(TextColor newColor) { Lock(); groupHoverColor = newColor; Unlock(); };
			unsigned int GetGroupIndent() { return groupIndent; };
			void SetGroupIndent(unsigned int newIndent);

			// A folded heading keeps its rows off the screen without moving any row
			// numbers: they simply aren't drawn and can't be reached. Clicking a
			// heading folds it, so a caller gets that for nothing.
			int GetGroupRowFor(int row);
			bool IsGroupFolded(int groupRow);
			void SetGroupFolded(int groupRow, bool fold);
			void ToggleGroup(int groupRow);
			void FoldAllGroups();
			void UnfoldAllGroups();

			// Whether the list draws a filled panel and a border around itself.
			// Off by default: a list laid out inside a window is already on one,
			// and a second panel drawn over the first reads as a seam. On for a
			// list that hangs over whatever is behind it, which without one is
			// rows of text floating on nothing.
			//
			// The panel is drawn around the list rather than inside it, so
			// nothing about where the rows land changes. A caller placing a
			// floating list leaves LIST_FLOAT_PADDING clear on every side of it.
			bool IsFloating() { return floating; };
			void SetFloating(bool float_);

			// A floating list is an overlay, and one that stays up: it hangs over
			// its window until whoever put it there takes it away. What it covers
			// hears no press or wheel on that point and is not hovered through
			// it: a box under the list would otherwise take the caret from the
			// press that was choosing from the list.
			//
			// A list is an overlay as well for as long as one of its rows is being
			// carried: the row is drawn over everything in the window, and Escape
			// puts it back.
			Hook* OverlayHook() { return this; };
			bool OverlayContains(unsigned int x, unsigned int y);
			bool OverlayIsTransient() { return IsCarryHeld(); };
			void DrawOverlay();
			void DismissOverlay();

			// Lets rows be carried. Each then has a handle ahead of it, and is picked
			// up by pressing anywhere on it and moving. It lands back in its own
			// list where that is in order, or in one of the lists named by
			// SetDropsTo(), and whoever owns the rows is told and moves them. Not
			// for a list that floats. One with headings can have its rows carried
			// out of it, but cannot be in order.
			//
			// With the keyboard on a list that is in order, Ctrl with the up and
			// down arrows moves the selected row.
			void SetDrops(Drops newDrops);
			void SetDropsTo(const std::vector<Listhook*>& lists) { Lock(); dropsTo = lists; Unlock(); };
			void SetOnRowDropped(std::function<void(const ListDrop&)> handler) { Lock(); onRowDropped = handler; Unlock(); };

			// A mark at the end of the selected row that does one thing to it, such
			// as taking it out. Not offered while there is a reason it cannot be
			// done. Enter does it too, in a list that does nothing else on a click.
			void SetRowAction(Icons::Kind icon, std::function<void(int)> handler);
			void SetRowActionOffered(bool offered) { Lock(); rowActionOffered = offered; Unlock(); };

			// For a filter that has to show what it matched whether or not its
			// heading was folded.
			bool IsFoldingSuspended() { return foldingSuspended; };
			void SetFoldingSuspended(bool suspend);

			// Selection. Rows are indexed as supplied to SetRows(), which clears
			// the selection because the rows no longer mean the same thing.
			// Selecting a row scrolls it into view.
			//
			// The mouse can let go of a selection as well as make one: clicking
			// the selected row again, or the empty space past the last row,
			// clears it. So whatever a caller hangs off the selection can always
			// be dismissed from the list itself.
			//
			// A row folded away under a heading cannot be selected, so naming one
			// moves on to the nearest row that can be. That way a caller can name
			// a row without having to know how the list is folded.
			int GetSelectedRow() { return selectedRow; };
			void SetSelectedRow(int row);
			void ClearSelection() { SetSelectedRow(-1); };

			// Moves the selection by whole rows on screen, as the arrow keys do,
			// stopping at the ends rather than wrapping. With nothing selected it
			// starts from the top of the visible rows, so the first press lands
			// somewhere the user can see. Rows folded away are not on screen, so a
			// folded group costs one row of travel rather than all of its own.
			void MoveSelection(int delta);

			const std::vector<ListColumn>& GetColumns() { return columns; };
			void SetColumns(const std::vector<ListColumn>& newColumns);

			// Where a column actually landed once its share of the width was
			// resolved. Both are 0 for an out of range index, and neither says
			// anything about a flowing column, which lands per row.
			unsigned int GetColumnX(unsigned int column);
			unsigned int GetColumnWidth(unsigned int column);

			// Row numbers are as supplied to SetRows(), headings and folded rows
			// included, so they mean the same thing however the list is folded.
			unsigned int GetRowCount() { return rows.size(); };
			bool IsGroupRow(int row);
			void SetRows(const std::vector<ListRow>& newRows);

			// Rows with no grouping, which is the common case.
			void SetRows(const std::vector<std::vector<std::string>>& newRows);

			// Height of one row, how much room the header takes, and how many
			// rows fit below it.
			unsigned int GetRowHeight();
			unsigned int GetHeaderHeight();
			unsigned int GetVisibleRows();

			// Width the columns have to lay out in, and the gutter kept clear on
			// the right for the scrollbar.
			unsigned int GetGutterWidth();
			unsigned int GetContentWidth();

			// How wide a list is whose columns come to this much.
			unsigned int GetWidthFor(unsigned int columnsWidth) {
				return LeadingWidth() + columnsWidth + TrailingWidth() + GetGutterWidth();
			};

			// Scrolling. The view is a window of GetVisibleRows() rows starting
			// at the top row; Scroll() stops at either end rather than wrapping.
			// Counted in rows on screen, so folding shortens the list.
			unsigned int GetFirstVisibleRow() { return scrollTop; };
			unsigned int GetLastVisibleRow();
			unsigned int GetMaxScrollTop();
			void SetScrollTop(unsigned int row);
			void Scroll(int rowDelta);
			bool CanScrollUp() { return scrollTop > 0; };
			bool CanScrollDown() { return scrollTop < GetMaxScrollTop(); };

			// The row under the mouse, or -1 if the mouse is elsewhere.
			int GetHoveredRow();

			// What to do when a row is clicked, told which row as it was numbered
			// when it was clicked. Run with the other queued events, as what a
			// click on any control sets off is.
			//
			// Separate from the selection, which a click also moves: a caller
			// wanting to know that a row was clicked cannot tell that from the
			// selection, since clicking the selected row again clears it and
			// clicking the same row twice changes nothing about it.
			void SetOnRowClicked(std::function<void(int)> handler) { Lock(); onRowClicked = handler; Unlock(); };

			// A list is a stop for the Tab key, unless it only hangs over
			// something to be picked from. With the keyboard on it the arrows,
			// Page Up and Down, Home and End move what is selected, and Enter or
			// Space does what a click on the selected row does.
			bool IsFocusable() { return !floating; };
			bool OnFocusKey(bool up, BYTE key);
			void SetOnRowRightClicked(std::function<void(int)> handler) { Lock(); onRowRightClicked = handler; Unlock(); };

			// True while the scrollbar thumb is being dragged, in which case the
			// list is following the mouse and clicks belong to the scrollbar.
			bool IsScrolling() { return draggingThumb; };

			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
			bool OnRightClick(bool up, unsigned int x, unsigned int y);

			// Which row is under a point, or -1 for the header, the scrollbar,
			// the empty space past the last row, or anywhere outside the list.
			// Rows are numbered as supplied to SetRows().
			int RowAt(unsigned int x, unsigned int y);
			bool OnMouseWheel(int notches, unsigned int x, unsigned int y);
			void OnDraw();

		private:
			void Paint();
	};
};
