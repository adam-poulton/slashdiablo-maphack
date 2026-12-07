#include "Listhook.h"
#include <algorithm>
#include "../../Atoms/Badgehook.h"
#include "../../Atoms/Scrollbar/Scrollbar.h"
#include "../../Atoms/Boxhook/Boxhook.h"
#include "../../Atoms/Framehook/Framehook.h"
#include "../../Atoms/Texthook/TextMetrics.h"
#include "../../../D2Ptrs.h"
#include "../../../Common.h"
#include "../../GroupStyle.h"
#include "../../ListDrag.h"
#include "../../RowAction.h"
#include "../../Molecules/Checkhook/Checkhook.h"

using namespace std;
using namespace Drawing;

#define LIST_ROW_PADDING	Tokens::Space::XXS
#define LIST_HEADER_GAP		Tokens::Space::XS

// How far left of a row's text its band starts, and how wide the accent down
// the chosen row's near edge is.
#define LIST_BAND_OUTSET	2
#define LIST_SELECTED_MARK	2

// How far a floating list's panel is drawn outside its rows, so the border does
// not sit against the text.
#define LIST_FLOAT_PADDING	3

// After the handle of a row that can be carried.
#define LIST_HANDLE_GAP		Tokens::Space::S

// After the last thing on the copy of a row.
#define LIST_COPY_PADDING	Tokens::Space::S

// The longest a list waits to be given its new rows after a drop.
#define LIST_LANDING_MS			250

// A group row is a heading, and what a heading looks like - its markers, its
// colours, the column the marker sits in and how far its rows are indented - is
// GroupStyle's, shared with every other panel that folds things away.

// The scrollbar sits in a gutter on the right, kept clear of the columns whether
// or not there is anything to scroll. How it looks and where its thumb goes are
// Scrollbar's, so the list and the scrolling box cannot come to differ.


Listhook::Listhook(HookVisibility visibility, unsigned int x, unsigned int y, unsigned int xSize, unsigned int ySize) :
Hook(visibility, x, y), xSize(xSize), ySize(ySize), font(Tokens::Type::Body), rowPadding(LIST_ROW_PADDING),
scrollTop(0), headerColor(Tokens::Text::Label),
groupColor(Tokens::Text::Heading), groupHoverColor(Tokens::Text::HeadingHover),
groupIndent(UI_GROUP_INDENT),
hasGroups(false), floating(false),
foldingSuspended(false),
selectedRow(-1),
drops(DropsNothing), pressedRow(-1), pressX(0), pressY(0), carried(false),
hasRowAction(false), rowActionOffered(true), rowActionIcon(Icons::Close), pressedAction(false),
draggingThumb(false), thumbGrabOffset(0) {
}

Listhook::Listhook(HookGroup* group, unsigned int x, unsigned int y, unsigned int xSize, unsigned int ySize) :
Hook(group, x, y), xSize(xSize), ySize(ySize), font(Tokens::Type::Body), rowPadding(LIST_ROW_PADDING),
scrollTop(0), headerColor(Tokens::Text::Label),
groupColor(Tokens::Text::Heading), groupHoverColor(Tokens::Text::HeadingHover),
groupIndent(UI_GROUP_INDENT),
hasGroups(false), floating(false),
foldingSuspended(false),
selectedRow(-1),
drops(DropsNothing), pressedRow(-1), pressX(0), pressY(0), carried(false),
hasRowAction(false), rowActionOffered(true), rowActionIcon(Icons::Close), pressedAction(false),
draggingThumb(false), thumbGrabOffset(0) {
}

Listhook::Carry Listhook::carry = {};

Listhook::~Listhook() {
	if (carry.from == this || carry.to == this)
		EndCarry();
}

void Listhook::SetSize(unsigned int newXSize, unsigned int newYSize) {
	Lock();
	const bool hadNoRows = GetVisibleRows() == 0;
	xSize = newXSize;
	ySize = newYSize;
	// Width decides the column pixels, height decides how many rows are visible,
	// and both of those move the floor the view has to sit above.
	Layout();
	ClampScroll();
	// A row selected before the list had any room, as on a tab that has yet to
	// be shown, could not be scrolled to then.
	if (hadNoRows)
		ScrollSelectionIntoView();
	Unlock();
}

void Listhook::SetFont(unsigned int newFont) {
	if (newFont < 14) {
		Lock();
		font = newFont;
		// A different font is a different row height and different text widths,
		// so both the columns and the view have to be worked out again.
		Layout();
		ClampScroll();
		Unlock();
	}
}

void Listhook::SetRowPadding(unsigned int padding) {
	Lock();
	rowPadding = (padding < LIST_ROW_PADDING) ? LIST_ROW_PADDING : padding;
	ClampScroll();
	Unlock();
}

void Listhook::SetRowCheck(int row, bool checked) {
	Lock();
	if (row >= 0 && row < (int)rows.size() && rows[row].check >= 0)
		rows[row].check = checked ? 1 : 0;
	Unlock();
}

void Listhook::SetColumns(const std::vector<ListColumn>& newColumns) {
	Lock();
	columns = newColumns;
	Layout();
	// Column headers can come and go, which changes the room left for rows.
	ClampScroll();
	Unlock();
}

void Listhook::SetRows(const std::vector<ListRow>& newRows) {
	// The rows a carried one was lifted from or would have landed among are gone.
	if (carry.from == this || carry.to == this)
		EndCarry();
	Lock();
	rows = newRows;
	hasGroups = false;
	for (unsigned int r = 0; r < rows.size() && !hasGroups; r++)
		hasGroups = rows[r].group;
	// Grouping decides the indent, which changes the width the columns share, so
	// the columns are resolved again rather than only the cells refitted.
	RebuildShown();
	Layout();
	selectedRow = -1;
	ClampScroll();
	Unlock();
}

void Listhook::SetRows(const std::vector<std::vector<std::string>>& newRows) {
	std::vector<ListRow> plain;
	plain.reserve(newRows.size());
	for (unsigned int r = 0; r < newRows.size(); r++)
		plain.push_back(ListRow(newRows[r]));
	SetRows(plain);
}

bool Listhook::IsGroupRow(int row) {
	return row >= 0 && row < (int)rows.size() && rows[row].group;
}

void Listhook::SetGroupIndent(unsigned int newIndent) {
	Lock();
	groupIndent = newIndent;
	Layout();
	Unlock();
}

// Zero without headings, so nothing is indented for a marker never drawn.
unsigned int Listhook::GroupLabelX() {
	return hasGroups ? GroupLabelOffset() : 0;
}

// An unlabelled heading cannot have been folded: there is nothing to key it on.
bool Listhook::IsFolded(unsigned int row) {
	if (foldingSuspended || !rows[row].group || rows[row].cells.empty())
		return false;
	return folded.find(rows[row].cells[0]) != folded.end();
}

unsigned int Listhook::GroupRowCount(unsigned int row) {
	unsigned int count = 0;
	for (unsigned int r = row + 1; r < rows.size() && !rows[r].group; r++)
		count++;
	return count;
}

// No marker while folding is suspended: a list that cannot be folded should not
// offer to be. The label still starts past the empty column, so nothing moves.
bool Listhook::HasGroupMarker(unsigned int row) {
	return !foldingSuspended && rows[row].group && !rows[row].cells.empty();
}

std::string Listhook::GroupLabel(unsigned int row) {
	return rows[row].cells.empty() ? "" : rows[row].cells[0];
}

// What is folded away cannot be counted off the screen, so the heading says.
std::string Listhook::GroupCount(unsigned int row) {
	if (!IsFolded(row))
		return "";
	return GroupCountText(GroupRowCount(row));
}

void Listhook::RebuildShown() {
	shown.clear();
	shown.reserve(rows.size());

	bool hiding = false;
	for (unsigned int r = 0; r < rows.size(); r++) {
		if (rows[r].group) {
			hiding = IsFolded(r);
			shown.push_back(r);
		} else if (!hiding) {
			shown.push_back(r);
		}
	}
}

int Listhook::ShownPosition(int row) {
	for (unsigned int i = 0; i < shown.size(); i++) {
		if ((int)shown[i] == row)
			return (int)i;
	}
	return -1;
}

int Listhook::PositionAtOrAfter(int row) {
	for (unsigned int i = 0; i < shown.size(); i++) {
		if ((int)shown[i] >= row)
			return (int)i;
	}
	return (int)shown.size();
}

// A selection folded away is let go of rather than quietly moved to a neighbour
// the user did not choose.
void Listhook::AfterFold() {
	RebuildShown();
	FitRows();	// the marker and count changed, even if no column did
	if (selectedRow >= 0 && ShownPosition(selectedRow) < 0)
		selectedRow = -1;
	ClampScroll();
	ScrollSelectionIntoView();
}

int Listhook::GetGroupRowFor(int row) {
	Lock();
	int group = -1;
	if (row >= 0 && row < (int)rows.size()) {
		for (int r = row; r >= 0; r--) {
			if (rows[r].group) {
				group = r;
				break;
			}
		}
	}
	Unlock();
	return group;
}

bool Listhook::IsGroupFolded(int groupRow) {
	return IsGroupRow(groupRow) && IsFolded((unsigned int)groupRow);
}

void Listhook::SetGroupFolded(int groupRow, bool fold) {
	if (!IsGroupRow(groupRow) || rows[groupRow].cells.empty())
		return;
	// Honouring this would record a fold nothing on screen reflects, which would
	// then spring open the moment folding resumed.
	if (foldingSuspended)
		return;

	Lock();
	const std::string& label = rows[groupRow].cells[0];
	if (fold)
		folded.insert(label);
	else
		folded.erase(label);
	AfterFold();
	Unlock();
}

void Listhook::ToggleGroup(int groupRow) {
	SetGroupFolded(groupRow, !IsGroupFolded(groupRow));
}

void Listhook::FoldAllGroups() {
	Lock();
	for (unsigned int r = 0; r < rows.size(); r++) {
		if (rows[r].group && !rows[r].cells.empty())
			folded.insert(rows[r].cells[0]);
	}
	AfterFold();
	Unlock();
}

void Listhook::UnfoldAllGroups() {
	Lock();
	folded.clear();
	AfterFold();
	Unlock();
}

void Listhook::SetFoldingSuspended(bool suspend) {
	if (suspend == foldingSuspended)
		return;
	Lock();
	foldingSuspended = suspend;
	AfterFold();
	Unlock();
}

void Listhook::ClampScroll() {
	unsigned int max = GetMaxScrollTop();
	if (scrollTop > max)
		scrollTop = max;
}

// Resolves each column's share of the list into pixels. Every column takes its
// gap and its minimum, and what is left over is handed out in proportion to the
// weights, so the columns always add up to exactly the width available and a
// resize does not leave a ragged edge or a gap.
void Listhook::Layout() {
	layout.assign(columns.size(), ColumnLayout());

	// Headings ignore all of this and run the full width from the edge.
	unsigned int indent = LeadingWidth() + RowIndent();
	unsigned int content = GetContentWidth();
	content = (content > TrailingWidth()) ? (content - TrailingWidth()) : 0;
	unsigned int available = (content > indent) ? (content - indent) : 0;
	unsigned int fixed = 0, totalWeight = 0;
	for (unsigned int c = 0; c < columns.size(); c++) {
		fixed += columns[c].gap + columns[c].minWidth;
		totalWeight += columns[c].weight;
	}

	unsigned int spare = (available > fixed) ? (available - fixed) : 0;
	unsigned int handedOut = 0, lastWeighted = columns.size();
	for (unsigned int c = 0; c < columns.size(); c++) {
		if (columns[c].weight > 0)
			lastWeighted = c;
	}

	unsigned int x = indent;
	for (unsigned int c = 0; c < columns.size(); c++) {
		x += columns[c].gap;

		unsigned int width = columns[c].minWidth;
		if (columns[c].weight > 0 && totalWeight > 0) {
			// The last weighted column takes the rounding remainder, so the row
			// finishes flush against the gutter rather than a pixel or two short.
			unsigned int share = (c == lastWeighted) ? (spare - handedOut) :
				((spare * columns[c].weight) / totalWeight);
			handedOut += share;
			width += share;
		}

		// A list too narrow to hold its minimums truncates on the right rather
		// than drawing cells out past the gutter.
		unsigned int edge = indent + available;
		if (x >= edge)
			width = 0;
		else if (x + width > edge)
			width = edge - x;

		layout[c] = ColumnLayout(x, width);
		x += width;
	}

	FitRows();
}

unsigned int Listhook::GetColumnX(unsigned int column) {
	return (column < layout.size()) ? layout[column].x : 0;
}

unsigned int Listhook::GetColumnWidth(unsigned int column) {
	return (column < layout.size()) ? layout[column].width : 0;
}

std::string Listhook::FitCell(const std::string& text, unsigned int width) {
	return Texthook::Fit(text, width, font);
}

void Listhook::FitRows() {
	fitted.clear();
	fitted.reserve(rows.size());
	cellX.clear();
	cellX.reserve(rows.size());
	groupCountX.assign(rows.size(), 0);
	unsigned int content = GetContentWidth();
	for (unsigned int r = 0; r < rows.size(); r++) {
		std::vector<std::string> cells;
		std::vector<unsigned int> positions;
		if (rows[r].group) {
			// The count is never cut, so the label is fitted to what is left of
			// the full width once the marker and the count have had their share.
			std::string count = GroupCount(r);
			unsigned int taken = GroupLabelX();
			if (count.length() > 0) {
				taken += UI_GROUP_COUNT_GAP +
					(unsigned int)Texthook::GetTextSize(count, font).x;
			}
			unsigned int width = (content > taken) ? (content - taken) : 0;

			std::string label = FitCell(GroupLabel(r), width);
			groupCountX[r] = GroupLabelX() + UI_GROUP_COUNT_GAP +
				(unsigned int)Texthook::GetTextSize(label, font).x;
			cells.push_back(label);
			cells.push_back(count);
		} else {
			// Where the cell before this one ended, for a column that flows on
			// from it rather than starting at a column of its own.
			unsigned int cursor = 0;
			for (unsigned int c = 0; c < layout.size() && c < rows[r].cells.size(); c++) {
				bool flows = (c > 0 && columns[c].flow);
				unsigned int x = flows ? (cursor + columns[c].gap) : layout[c].x;

				// A flow is laid out against the rest of the line rather than
				// against a share of it, from the column it runs on from onward,
				// so the line is only cut where it runs out.
				unsigned int width = layout[c].width;
				if (flows || (c + 1 < columns.size() && columns[c + 1].flow))
					width = (content > x + TrailingWidth()) ? (content - x - TrailingWidth()) : 0;

				std::string cell = FitCell(rows[r].cells[c], width);
				cursor = x + (unsigned int)Texthook::GetTextSize(cell, font).x;
				cells.push_back(cell);
				positions.push_back(x);
			}
		}
		fitted.push_back(cells);
		cellX.push_back(positions);
	}
}

unsigned int Listhook::GetRowHeight() {
	return BaselineOffset(font) + rowPadding;
}

unsigned int Listhook::GetHeaderHeight() {
	for (unsigned int c = 0; c < columns.size(); c++) {
		if (columns[c].header.length() > 0)
			return BaselineOffset(font) + LIST_HEADER_GAP;
	}
	return 0;
}

unsigned int Listhook::GetVisibleRows() {
	unsigned int headerHeight = GetHeaderHeight();
	if (ySize <= headerHeight)
		return 0;
	return (ySize - headerHeight) / GetRowHeight();
}

// Always reserved, so the columns keep the same widths whether or not there is
// enough to scroll and the rows don't shuffle sideways as the list is filtered.
unsigned int Listhook::GetGutterWidth() {
	return Scrollbar::GutterWidth();
}

unsigned int Listhook::GetContentWidth() {
	unsigned int gutter = GetGutterWidth();
	return (xSize > gutter) ? (xSize - gutter) : 0;
}

// Naming a folded row lands on the nearest row that is not, so a caller need not
// know how the list is folded.
void Listhook::SetSelectedRow(int row) {
	Lock();
	if (row < 0 || row >= (int)rows.size()) {
		selectedRow = -1;
	} else if (ShownPosition(row) >= 0) {
		selectedRow = row;
	} else {
		int at = PositionAtOrAfter(row);
		if (at >= (int)shown.size())
			at = (int)shown.size() - 1;
		selectedRow = (at >= 0) ? (int)shown[at] : -1;
	}
	ScrollSelectionIntoView();
	Unlock();
}

// Scrolls by as little as possible, so walking down the list with the arrow keys
// moves the view a row at a time instead of jumping the selection to the middle.
void Listhook::ScrollSelectionIntoView() {
	unsigned int visible = GetVisibleRows();
	int position = ShownPosition(selectedRow);
	if (position < 0 || visible == 0)
		return;
	unsigned int row = (unsigned int)position;
	if (row < scrollTop)
		scrollTop = row;
	else if (row >= scrollTop + visible)
		scrollTop = row - visible + 1;
}

void Listhook::MoveSelection(int delta) {
	if (shown.empty() || delta == 0)
		return;

	Lock();
	int last = (int)shown.size() - 1;

	// Counted in rows on screen, so a folded group costs one row of travel.
	int target;
	if (selectedRow < 0) {
		// Nothing selected yet, so step in from the edge the user is heading
		// away from rather than from the top of the list they cannot see.
		unsigned int visible = GetVisibleRows();
		int edge = (visible > 0) ? (int)(scrollTop + visible - 1) : (int)scrollTop;
		target = (delta > 0) ? (int)scrollTop : edge;
	} else {
		target = ShownPosition(selectedRow) + delta;
	}
	if (target < 0)
		target = 0;
	if (target > last)
		target = last;

	selectedRow = (int)shown[target];
	ScrollSelectionIntoView();
	Unlock();
}

int Listhook::RowAt(unsigned int x, unsigned int y) {
	unsigned int top = GetY() + GetHeaderHeight();
	if (x < GetX() || x > GetX() + GetContentWidth() || y < top)
		return -1;
	unsigned int offset = (y - top) / GetRowHeight();
	if (offset >= GetVisibleRows())
		return -1;
	unsigned int position = GetFirstVisibleRow() + offset;
	return (position < shown.size()) ? (int)shown[position] : -1;
}

void Listhook::SetFloating(bool float_) {
	Lock();
	floating = float_;
	if (float_)
		Overlays::Open(this);
	else
		Overlays::Close(this);
	Unlock();
}

// The panel it draws for itself, rather than its rows, since that is what is
// actually covering whatever is underneath.
bool Listhook::OverlayContains(unsigned int x, unsigned int y) {
	unsigned int left = (GetX() > LIST_FLOAT_PADDING) ? (GetX() - LIST_FLOAT_PADDING) : 0;
	unsigned int top = (GetY() > LIST_FLOAT_PADDING) ? (GetY() - LIST_FLOAT_PADDING) : 0;
	return x >= left && y >= top && x < left + GetXSize() + (2 * LIST_FLOAT_PADDING) &&
		y < top + GetYSize() + (2 * LIST_FLOAT_PADDING);
}

// Nothing is hovered through a list drawn over this one. Without this a row
// under the cursor lights up behind whatever is covering it, and a panel that
// follows the hovered row describes something the player cannot even see.
int Listhook::GetHoveredRow() {
	if (carry.from)
		return -1;
	unsigned int x = (unsigned int)Hook::GetMouseX();
	unsigned int y = (unsigned int)Hook::GetMouseY();
	if (IsCoveredAt(x, y))
		return -1;
	return RowAt(x, y);
}

bool Listhook::OnFocusKey(bool up, BYTE key) {
	const bool moves = key == VK_UP || key == VK_DOWN || key == VK_PRIOR || key == VK_NEXT ||
		key == VK_HOME || key == VK_END;
	const bool acts = key == VK_RETURN || key == VK_SPACE;
	if (!moves && !acts)
		return false;
	if (up)
		return true;

	if (drops == DropsInOrder && (key == VK_UP || key == VK_DOWN) &&
			(GetKeyState(VK_CONTROL) & 0x8000)) {
		const int to = selectedRow + (key == VK_UP ? -1 : 1);
		if (selectedRow >= 0 && to >= 0 && to < (int)rows.size() && onRowDropped) {
			std::function<void(const ListDrop&)> told = onRowDropped;
			const ListDrop drop = { selectedRow, this, (unsigned int)to };
			Post([told, drop]() { told(drop); });
		}
		return true;
	}

	if (acts) {
		const int row = selectedRow;
		if (row < 0 || row >= (int)rows.size())
			return true;
		if (rows[row].group) {
			ToggleGroup(row);
		} else if (onRowClicked) {
			std::function<void(int)> told = onRowClicked;
			Post([told, row]() { told(row); });
		} else if (hasRowAction && rowActionOffered) {
			std::function<void(int)> told = onRowAction;
			Post([told, row]() { told(row); });
		}
		return true;
	}

	// A screenful less one row, so the row being read stays on screen.
	const int visible = (int)GetVisibleRows();
	const int page = visible > 1 ? visible - 1 : 1;
	switch (key) {
		case VK_UP:		MoveSelection(-1); break;
		case VK_DOWN:	MoveSelection(1); break;
		case VK_PRIOR:	MoveSelection(-page); break;
		case VK_NEXT:	MoveSelection(page); break;
		case VK_HOME:	SetSelectedRow(0); break;
		case VK_END:	SetSelectedRow((int)rows.size() - 1); break;
	}
	return true;
}

// The right button says nothing about the selection, the folding or the view: it
// reports which row it landed on and leaves what that means to the caller. A
// press outside the list is not the list's, so it is not taken.
bool Listhook::OnRightClick(bool up, unsigned int x, unsigned int y) {
	if (!IsActive())
		return false;
	if (RowAt(x, y) < 0)
		return false;
	if (!up)
		return true;

	const int row = RowAt(x, y);
	if (onRowRightClicked) {
		std::function<void(int)> told = onRowRightClicked;
		Post([told, row]() { told(row); });
	}
	return true;
}

// Kept at least a row tall so there is always something to grab, however long
// the list gets.
unsigned int Listhook::ScrollThumbHeight() {
	return Scrollbar::ThumbHeight(ScrollTrackHeight(), GetVisibleRows(),
		shown.size(), GetRowHeight());
}

unsigned int Listhook::ScrollThumbTop() {
	return Scrollbar::ThumbTop(ScrollTrackTop(), ScrollTrackHeight(),
		ScrollThumbHeight(), scrollTop, GetMaxScrollTop());
}

bool Listhook::InScrollbar(unsigned int x, unsigned int y) {
	if (GetMaxScrollTop() == 0)
		return false;
	return Scrollbar::InBar(x, y, GetX() + xSize - Scrollbar::Width(),
		ScrollTrackTop(), ScrollTrackHeight());
}

// Turns a thumb position back into a top row. Works in whole pixels of travel,
// so the thumb sits under the cursor rather than snapping to row boundaries.
void Listhook::DragThumbTo(unsigned int mouseY) {
	unsigned int max = GetMaxScrollTop();
	unsigned int travel = ScrollTrackHeight() - ScrollThumbHeight();
	if (max == 0 || travel == 0)
		return;

	int top = (int)mouseY - thumbGrabOffset - (int)ScrollTrackTop();
	scrollTop = Scrollbar::ScrollForThumbTop(top, travel, max);
}

// Selects the row that was clicked, lets go of it if it was already selected, and
// lets go of the selection entirely for a click on the empty space past the last
// row. Clicks on the scrollbar move the view instead, and clicks outside the list
// are left alone.
bool Listhook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	// Nothing is held once the button is up, wherever it came up.
	const bool onAction = pressedAction;
	if (up) {
		pressedRow = -1;
		pressedAction = false;
	}
	// Let go of the thumb wherever the button comes up, since a drag usually
	// ends with the mouse somewhere off the bar.
	if (up && draggingThumb) {
		Lock();
		draggingThumb = false;
		Unlock();
		return true;
	}
	if (!IsActive())
		return false;

	// The release of a press that became a carry is the drop, or nothing where
	// Escape has already put the row back.
	if (up && carried) {
		carried = false;
		if (!IsCarryHeld())
			return true;
		if (!carry.to || !carry.to->WouldMove() || !onRowDropped) {
			EndCarry();
			return true;
		}
		const ListDrop drop = { carry.row, carry.to, carry.to->LandingPlace() };
		carry.landedAt = BHGetTickCount();
		Overlays::Close(this);
		std::function<void(const ListDrop&)> told = onRowDropped;
		Post([told, drop]() { told(drop); });
		return true;
	}

	if (InScrollbar(x, y)) {
		Lock();
		unsigned int thumbTop = ScrollThumbTop(), thumbHeight = ScrollThumbHeight();
		if (!up) {
			if (y >= thumbTop && y <= thumbTop + thumbHeight) {
				draggingThumb = true;
				thumbGrabOffset = (int)(y - thumbTop);
			} else {
				// Clicking the empty track jumps a screenful towards the click,
				// then follows the mouse from the middle of the thumb so the
				// drag carries on from there.
				unsigned int visible = GetVisibleRows();
				int page = (visible > 1) ? (int)(visible - 1) : 1;
				Scroll((y < thumbTop) ? -page : page);
				draggingThumb = true;
				thumbGrabOffset = (int)(ScrollThumbHeight() / 2);
			}
		}
		Unlock();
		return true;
	}

	unsigned int top = GetY() + GetHeaderHeight();
	unsigned int rowHeight = GetRowHeight();
	if (x < GetX() || x > GetX() + xSize || y < top || y > GetY() + ySize)
		return false;

	// Take the press so that the release is paired back to this list; which row
	// was clicked is worked out on the release, as it is for every other control.
	if (!up) {
		if (IsCarrying())
			EndCarry();
		carried = false;
		pressedAction = InRowAction(x, y);
		pressedRow = drops != DropsNothing && !pressedAction ? RowAt(x, y) : -1;
		if (IsGroupRow(pressedRow))
			pressedRow = -1;
		pressX = (int)x;
		pressY = (int)y;
		return true;
	}
	if (onAction) {
		if (InRowAction(x, y) && onRowAction) {
			std::function<void(int)> told = onRowAction;
			const int row = selectedRow;
			Post([told, row]() { told(row); });
		}
		return true;
	}

	unsigned int offset = (y - top) / rowHeight;
	unsigned int position = GetFirstVisibleRow() + offset;
	unsigned int index = (position < shown.size()) ? shown[position] : rows.size();
	if (offset >= GetVisibleRows() || index >= rows.size()) {
		// The empty space past the last row is still part of the list, and
		// clicking it lets go of the selection. That is the usual way to dismiss
		// whatever the selection was putting on screen.
		ClearSelection();
		return true;
	}

	// Folding is all a heading does under the mouse. The selection says where the
	// keyboard is, and a mouse that has moved on leaves nothing behind it: a
	// heading left selected by a click reads as still being pointed at long after
	// the cursor has gone.
	if (rows[index].group) {
		ToggleGroup((int)index);
		return true;
	}

	// Clicking the selected row again lets go of it, so a selection can be
	// dropped without leaving the list or having to clear the search.
	SetSelectedRow((selectedRow == (int)index) ? -1 : (int)index);
	if (onRowClicked) {
		std::function<void(int)> told = onRowClicked;
		const int row = (int)index;
		Post([told, row]() { told(row); });
	}
	return true;
}

// The wheel scrolls the list under the mouse. The whole list area answers to it,
// including the header and any blank space below the last row, so the target
// doesn't shrink as the list is filtered down.
bool Listhook::OnMouseWheel(int notches, unsigned int x, unsigned int y) {
	if (!IsActive() || GetMaxScrollTop() == 0)
		return false;
	if (x < GetX() || x > GetX() + xSize || y < GetY() || y > GetY() + ySize)
		return false;

	Scroll(-notches * (int)Scrollbar::WheelRows());
	return true;
}

unsigned int Listhook::GetLastVisibleRow() {
	unsigned int last = scrollTop + GetVisibleRows();
	if (last > shown.size())
		last = shown.size();
	return last;
}

unsigned int Listhook::GetMaxScrollTop() {
	unsigned int visible = GetVisibleRows();
	if (visible == 0 || shown.size() <= visible)
		return 0;
	return shown.size() - visible;
}

void Listhook::SetScrollTop(unsigned int row) {
	Lock();
	unsigned int max = GetMaxScrollTop();
	scrollTop = (row > max) ? max : row;
	Unlock();
}

void Listhook::Scroll(int rowDelta) {
	Lock();
	unsigned int max = GetMaxScrollTop();
	if (rowDelta < 0) {
		unsigned int back = (unsigned int)(-rowDelta);
		scrollTop = (back > scrollTop) ? 0 : (scrollTop - back);
	} else {
		scrollTop += (unsigned int)rowDelta;
		if (scrollTop > max)
			scrollTop = max;
	}
	Unlock();
}

// A floating list is drawn with the overlays, after everything else in its
// window, rather than where it happens to stand among the window's hooks.
void Listhook::OnDraw() {
	if (!IsActive()) {
		// A list that has stopped being drawn can't be being dragged either.
		draggingThumb = false;
		pressedRow = -1;
		if (IsCarrying())
			EndCarry();
		return;
	}
	FollowCarry();
	if (!floating)
		Paint();
}

void Listhook::SetDrops(Drops newDrops) {
	Lock();
	drops = newDrops;
	Layout();
	Unlock();
}

void Listhook::SetRowAction(Icons::Kind icon, std::function<void(int)> handler) {
	Lock();
	hasRowAction = true;
	rowActionIcon = icon;
	onRowAction = handler;
	Layout();
	Unlock();
}

unsigned int Listhook::LeadingWidth() {
	if (drops != DropsNothing)
		return RowCarry::HandleInset + RowCarry::HandleSize + LIST_HANDLE_GAP;
	return hasGroups ? 0 : RowInset;
}

unsigned int Listhook::RowIndent() {
	return hasGroups ? GroupLabelX() + groupIndent : 0;
}

unsigned int Listhook::TrailingWidth() {
	return hasRowAction ? RowAction::Width : 0;
}

// The end of the band, which starts outside the list by its outset.
unsigned int Listhook::RowRight() {
	return GetX() + GetContentWidth() - LIST_BAND_OUTSET;
}

bool Listhook::InRowAction(unsigned int x, unsigned int y) {
	return hasRowAction && rowActionOffered && selectedRow >= 0 && !IsGroupRow(selectedRow) && !carry.from &&
		x >= RowRight() - RowAction::Width && RowAt(x, y) == selectedRow;
}

unsigned int Listhook::LandingPlace() {
	return drops == DropsInOrder ?
		ListDrag::PlaceIn(carry.gap, IsCarrying() ? ShownPosition(carry.row) : -1) : 0;
}

bool Listhook::WouldMove() {
	return !IsCarrying() || (int)LandingPlace() != ShownPosition(carry.row);
}

void Listhook::StartCarry() {
	const int position = ShownPosition(pressedRow);
	if (position < (int)scrollTop)
		return;
	const int top = (int)(GetY() + GetHeaderHeight() + (position - scrollTop) * GetRowHeight());
	carry = Carry();
	carry.from = this;
	carry.row = pressedRow;
	const unsigned int left = GetX() - LIST_BAND_OUTSET + RowIndent(), right = RowRight();
	carry.grabX = RowCarry::GrabAlong(pressX - (int)left, CopyWidth(pressedRow));
	carry.grabY = pressY - top;
	carry.copy.PickUp((int)left, right > left ? right - left : 0);
	carried = true;
	Overlays::Open(this);
}

void Listhook::EndCarry() {
	Listhook* const from = carry.from;
	carry = Carry();
	if (from)
		Overlays::Close(from);
}

// There is no mouse move event, so a row follows the cursor here, once a frame.
void Listhook::FollowCarry() {
	if (IsCarrying() && carry.landedAt) {
		if (BHGetTickCount() - carry.landedAt > LIST_LANDING_MS)
			EndCarry();
		return;
	}
	if (pressedRow < 0)
		return;
	const int x = Hook::GetMouseX(), y = Hook::GetMouseY();
	if (!IsCarrying()) {
		if (carried || !RowCarry::HasMoved(x, y, pressX, pressY))
			return;
		StartCarry();
		if (!IsCarrying())
			return;
	}

	std::vector<Listhook*> lists(dropsTo);
	if (drops == DropsInOrder)
		lists.push_back(this);
	Listhook* over = NULL;
	for (Listhook* each : lists) {
		const int reach = RowCarry::Reach * (int)each->GetRowHeight();
		if (each->IsActive() && x >= (int)each->GetX() && x < (int)(each->GetX() + each->xSize) &&
				y >= (int)each->GetY() - reach && y < (int)(each->GetY() + each->ySize) + reach)
			over = each;
	}
	carry.to = over;
	if (!over || over->drops != DropsInOrder)
		return;

	const int top = (int)(over->GetY() + over->GetHeaderHeight());
	const int rowHeight = (int)over->GetRowHeight();
	const int bottom = top + (int)over->GetVisibleRows() * rowHeight;
	const int middle = y - carry.grabY + (int)GetRowHeight() / 2;
	const unsigned long long tick = BHGetTickCount();
	if ((y < top || y >= bottom) && tick - carry.scrolledAt >= RowCarry::ScrollMs) {
		over->Scroll(y < top ? -1 : 1);
		carry.scrolledAt = tick;
	}
	carry.gap = ListDrag::GapAt(middle, top, rowHeight, over->GetFirstVisibleRow(), over->GetLastVisibleRow());
}

void Listhook::DismissOverlay() {
	if (IsCarrying())
		EndCarry();
}

void Listhook::DrawOverlay() {
	if (floating)
		Paint();
	if (!IsCarryHeld())
		return;
	Lock();
	RowCarry::Copy::Place at = RowCarry::InHand(carry.grabX, carry.grabY, CopyWidth(carry.row));
	if (carry.to) {
		at.x = (int)(carry.to->GetX() - LIST_BAND_OUTSET);
		at.width = carry.to->GetContentWidth();
	}
	at = carry.copy.Toward(carry.to, at);
	RowCarry::DrawCopy(at, GetRowHeight());
	if (carry.to)
		carry.to->DrawLanding();
	DrawRow((unsigned int)carry.row, at.x + LIST_BAND_OUTSET - RowIndent(), at.y, RowInHand,
		at.x + at.width - LIST_COPY_PADDING);
	Unlock();
}

unsigned int Listhook::CopyWidth(unsigned int row) {
	const unsigned int start = RowIndent(), content = GetContentWidth();
	unsigned int end = start + LeadingWidth();
	for (unsigned int c = 0; c < fitted[row].size(); c++) {
		if (columns[c].carried && fitted[row][c].length() > 0)
			end = cellX[row][c] + (columns[c].badge ? Badgehook::WidthOf(fitted[row][c]) :
				(unsigned int)Texthook::GetTextSize(fitted[row][c], font).x);
	}
	return (std::min)(content > start ? content - start : 0,
		LIST_BAND_OUTSET + end - start + LIST_COPY_PADDING);
}

// A list that is in order has a line where the row would land, unless that is where
// it is. One that is not is edged as a whole, as the row lands wherever it is let go.
void Listhook::DrawLanding() {
	const unsigned int x = GetX() - LIST_BAND_OUTSET, width = GetContentWidth();
	if (drops == DropsAnywhere)
		Framehook::DrawEdge(x, GetY(), width, ySize, Tokens::Fill::Accent);
	else if (WouldMove())
		RowCarry::DrawLanding(x, GetY() + GetHeaderHeight() + (carry.gap - scrollTop) * GetRowHeight(), width);
}

void Listhook::DrawRow(unsigned int row, unsigned int x, unsigned int y, RowLook look,
		unsigned int end) {
	const unsigned int rowHeight = GetRowHeight();
	const bool lit = look == RowLit || look == RowInHand;
	if (drops != DropsNothing)
		RowCarry::DrawHandle(x + RowIndent(), y, rowHeight, look == RowInHand ? Tokens::Fill::Lit :
			lit ? Tokens::Fill::Mark : Tokens::Fill::Edge);
	if (rows[row].check >= 0 && !cellX[row].empty()) {
		const unsigned int inset = rowHeight > CHECK_BOX_SIZE ? (rowHeight - CHECK_BOX_SIZE) / 2 : 0;
		Checkhook::DrawBox(x + cellX[row][0], y + inset, rows[row].check > 0, look != RowLeftBehind, lit);
	}
	const unsigned int textY = y + TextInset(font, rowHeight);
	const unsigned int badgeInset = rowHeight > Badgehook::Height() ? (rowHeight - Badgehook::Height()) / 2 : 0;
	for (unsigned int c = 0; c < fitted[row].size(); c++) {
		if (fitted[row][c].length() == 0 || (look == RowInHand && !columns[c].carried))
			continue;
		if (columns[c].badge) {
			Badgehook::Paint(x + cellX[row][c], y + badgeInset, fitted[row][c], Badgehook::Neutral);
			continue;
		}
		// The selected row is lit the same way as a hovered one, so the
		// columns keep their own colours instead of the whole row going flat.
		TextColor color = columns[c].color;
		if (c < rows[row].colors.size() && rows[row].colors[c] != Disabled)
			color = rows[row].colors[c];
		// Over the top of either, so the lift is the last word.
		if (lit && columns[c].hoverColor != Disabled)
			color = columns[c].hoverColor;
		if (look == RowLeftBehind)
			color = Tokens::Text::Disabled;
		const unsigned int at = x + cellX[row][c];
		Texthook::Draw(at, textY, None, font, color, "%s", look == RowInHand ?
			FitCell(fitted[row][c], end > at ? end - at : 0).c_str() : fitted[row][c].c_str());
	}
}

void Listhook::Paint() {

	Lock();
	// Before anything else, so the rows and the scrollbar are drawn onto it. A
	// solid fill rather than a translucent one: what is behind a floating list
	// is whatever it is covering, and reading through to it is what makes the
	// rows hard to read.
	if (floating) {
		unsigned int panelX = (GetX() > LIST_FLOAT_PADDING) ?
			(GetX() - LIST_FLOAT_PADDING) : 0;
		unsigned int panelY = (GetY() > LIST_FLOAT_PADDING) ?
			(GetY() - LIST_FLOAT_PADDING) : 0;
		unsigned int panelW = xSize + (2 * LIST_FLOAT_PADDING);
		unsigned int panelH = ySize + (2 * LIST_FLOAT_PADDING);
		D2GFX_DrawRectangle(panelX, panelY, panelX + panelW, panelY + panelH, Tokens::Fill::Raised, BTNormal);
		Framehook::DrawEdge(panelX, panelY, panelW, panelH);
	}

	unsigned int rowHeight = GetRowHeight();
	// There is no mouse move event to hang a drag off, so the thumb catches up
	// with the cursor here, once per frame.
	if (draggingThumb)
		DragThumbTo(Hook::GetMouseY());
	unsigned int contentWidth = GetContentWidth();
	unsigned int y = GetY();

	bool hasHeader = false;
	for (unsigned int c = 0; c < columns.size(); c++) {
		if (columns[c].header.length() == 0)
			continue;
		hasHeader = true;
		Texthook::Draw(GetX() + layout[c].x, y, None, font,
				columns[c].headerColor != Disabled ? columns[c].headerColor : headerColor, "%s",
				columns[c].header.c_str());
	}
	if (hasHeader)
		y += BaselineOffset(font) + LIST_HEADER_GAP;

	int hovered = GetHoveredRow();
	// Whether a row is lit under the mouse, which a column that lifts says.
	bool lifts = false;
	for (unsigned int c = 0; c < columns.size(); c++)
		if (columns[c].hoverColor != Disabled)
			lifts = true;
	unsigned int first = GetFirstVisibleRow(), last = GetLastVisibleRow();
	unsigned int textInset = TextInset(font, rowHeight);
	for (unsigned int position = first; position < last; position++, y += rowHeight) {
		unsigned int r = shown[position];
		if (r >= fitted.size())
			continue;
		unsigned int textY = y + textInset;

		if (rows[r].group) {
			bool selected = ((int)r == selectedRow);
			if (selected)
				Boxhook::Draw(GetX() - 2, y, contentWidth, rowHeight, Tokens::Fill::Band, BTNormal);

			TextColor color = ((selected || (int)r == hovered) &&
				groupHoverColor != Disabled) ? groupHoverColor : groupColor;

			if (HasGroupMarker(r))
				DrawGroupMarker(GetX(), textY, BaselineOffset(font), IsFolded(r));
			if (fitted[r].size() > 0 && fitted[r][0].length() > 0) {
				Texthook::Draw(GetX() + GroupLabelX(), textY, None, font, color, "%s",
					fitted[r][0].c_str());
			}
			if (fitted[r].size() > 1 && fitted[r][1].length() > 0) {
				Texthook::Draw(GetX() + groupCountX[r], textY, None, font,
					Tokens::Text::Muted, "%s", fitted[r][1].c_str());
			}
			continue;
		}

		// The row being carried stays where it is until the list is given its rows
		// with it moved.
		if (IsCarrying() && (int)r == carry.row) {
			RowCarry::DrawPlaceholder(GetX() - LIST_BAND_OUTSET, y, contentWidth, rowHeight);
			DrawRow(r, GetX(), y, RowLeftBehind);
			continue;
		}
		bool selected = ((int)r == selectedRow);
		// A band behind the selected row with the accent down its near edge,
		// and a fainter one behind the row under the mouse where a click on
		// the row does something, so the two are never taken for each other.
		if (selected) {
			Boxhook::Draw(GetX() - LIST_BAND_OUTSET, y, contentWidth, rowHeight, Tokens::Fill::Band, BTNormal);
			Boxhook::Draw(GetX() - LIST_BAND_OUTSET, y, LIST_SELECTED_MARK, rowHeight,
				Tokens::Fill::Accent, BTNormal);
		} else if ((int)r == hovered && lifts) {
			Boxhook::Draw(GetX() - LIST_BAND_OUTSET, y, contentWidth, rowHeight, Tokens::Fill::Hover, BTNormal);
		}
		if (selected && hasRowAction && rowActionOffered && !carry.from)
			RowAction::Draw(rowActionIcon, RowRight(), y, rowHeight,
				InRowAction(Hook::GetMouseX(), Hook::GetMouseY()));
		DrawRow(r, GetX(), y, selected || (int)r == hovered ? RowLit : RowAtRest);
	}

	// The scrollbar: a shaded rail down the gutter with a lighter thumb whose
	// length and position say how much of the list is on screen and where in it
	// we are. Only drawn when there is something to scroll, so a short list is
	// left clean.
	if (GetMaxScrollTop() > 0) {
		bool lit = draggingThumb || InScrollbar(Hook::GetMouseX(), Hook::GetMouseY());
		Scrollbar::Draw(GetX() + xSize - Scrollbar::Width(), ScrollTrackTop(),
			ScrollTrackHeight(), ScrollThumbTop(), ScrollThumbHeight(), lit);
	}
	Unlock();
}
