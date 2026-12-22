#include "Tablehook.h"
#include <algorithm>
#include "../../Atoms/Boxhook/Boxhook.h"
#include "../../Atoms/Icons/Icons.h"
#include "../../Atoms/Linehook/Linehook.h"
#include "../../Atoms/Scrollbar/Scrollbar.h"
#include "../../Atoms/Texthook/Texthook.h"
#include "../../Atoms/Texthook/TextMetrics.h"
#include "../../GroupStyle.h"
#include "../../Molecules/Checkhook/Checkhook.h"
#include "../../RowAction.h"

using namespace Drawing;

#define TABLE_FONT			Tokens::Type::Body

// The pitch a cell's lines are drawn at, which is the pitch every block of text
// in a window is, and the clear space a row keeps above its first line and
// below its last.
#define TABLE_LINE_HEIGHT	12
#define TABLE_ROW_PADDING	Tokens::Space::XXS
#define TABLE_RULE			1

// Between two columns, and ahead of the first and after the last, so that no
// cell stands against the end of a rule.
#define TABLE_COLUMN_GAP	Tokens::Space::L
#define TABLE_INSET			Tokens::Space::XS

// A row's rule only keeps the eye on its line, so it is fainter than the one
// under the headings, which parts them from the rows.
#define TABLE_ROW_RULE_OPACITY	50

// The arrow beside the heading the rows are sorted by, and a cell's mark. Both
// odd, so each has a middle pixel to be centred on.
#define TABLE_ARROW_SIZE	7
#define TABLE_ARROW_GAP		Tokens::Space::XS
#define TABLE_MARK_SIZE		7

// The accent down the near edge of the row picked.
#define TABLE_SELECTED_MARK	2

// How many widths are remembered before they are forgotten and measured again.
#define TABLE_MEASURED_MOST	8192

Tablehook::Tablehook(HookVisibility visibility, unsigned int x, unsigned int y, unsigned int xSize,
		unsigned int ySize) :
	Hook(visibility, x, y), foldingSuspended(false), xSize(xSize), ySize(ySize), scrollTop(0),
	selects(false), hasRowAction(false), rowActionOffered(true), rowActionIcon(Icons::Close),
	draggingThumb(false), thumbGrabOffset(0), pressedHeader(-1), pressedBody(false),
	pressedAction(false), pressedTick(-1) {
}

Tablehook::Tablehook(HookGroup* group, unsigned int x, unsigned int y, unsigned int xSize,
		unsigned int ySize) :
	Hook(group, x, y), foldingSuspended(false), xSize(xSize), ySize(ySize), scrollTop(0),
	selects(false), hasRowAction(false), rowActionOffered(true), rowActionIcon(Icons::Close),
	draggingThumb(false), thumbGrabOffset(0), pressedHeader(-1), pressedBody(false),
	pressedAction(false), pressedTick(-1) {
}

unsigned int Tablehook::Measure(const std::string& text) {
	std::unordered_map<std::string, unsigned int>::iterator known = measured.find(text);
	if (known != measured.end())
		return known->second;
	if (measured.size() >= TABLE_MEASURED_MOST)
		measured.clear();
	const unsigned int width = (unsigned int)Texthook::GetTextSize(text, TABLE_FONT).x;
	measured[text] = width;
	return width;
}

unsigned int Tablehook::HeaderHeight() {
	return TABLE_LINE_HEIGHT + 2 * TABLE_ROW_PADDING + TABLE_RULE;
}

unsigned int Tablehook::BodyHeight() {
	return ySize > HeaderHeight() ? ySize - HeaderHeight() : 0;
}

unsigned int Tablehook::ContentWidth() {
	const unsigned int gutter = Scrollbar::GutterWidth();
	return xSize > gutter ? xSize - gutter : 0;
}

// Under a section's heading the columns start in from its label, as the rows of
// a list do under theirs, so a heading is never taken for a cell.
unsigned int Tablehook::SectionIndent() {
	return sections.empty() ? 0 : GroupLabelOffset() + UI_GROUP_INDENT;
}

unsigned int Tablehook::TrailingWidth() {
	return hasRowAction ? RowAction::Width : 0;
}

unsigned int Tablehook::WidthOf(const std::string& text) {
	return (unsigned int)Texthook::GetTextSize(text, TABLE_FONT).x;
}

// Room for the heading whole, with the arrow it gains once the rows are sorted
// by it, so that sorting neither cuts a heading short nor moves it. A centred
// heading keeps as much clear on its other side, which is what leaves it in the
// middle with the arrow beside it.
unsigned int Tablehook::Least(const TableColumn& column) {
	unsigned int heading = column.header.empty() ? 0 : Measure(column.header);
	if (heading > 0 && column.sorts)
		heading += (column.align == Center ? 2 : 1) * (TABLE_ARROW_SIZE + TABLE_ARROW_GAP);
	return (std::max)(column.least, heading);
}

unsigned int Tablehook::GetMinXSize() {
	Lock();
	unsigned int width = 2 * TABLE_INSET + SectionIndent() + TrailingWidth() + Scrollbar::GutterWidth();
	for (const TableColumn& column : columns)
		width += Least(column);
	if (!columns.empty())
		width += ((unsigned int)columns.size() - 1) * TABLE_COLUMN_GAP;
	Unlock();
	return width;
}

void Tablehook::LayColumns() {
	std::vector<Flex::Item> items;
	for (const TableColumn& column : columns) {
		const int least = (int)Least(column);
		items.push_back(Flex::Item(least, (int)column.weight, 0, least));
	}
	const int indent = TABLE_INSET + (int)SectionIndent();
	const int room = (int)ContentWidth() - indent - TABLE_INSET - (int)TrailingWidth();
	spans = Flex::Distribute(items, room > 0 ? room : 0, TABLE_COLUMN_GAP, Flex::JustifyStart);
	for (Flex::Span& span : spans)
		span.at += indent;
}

void Tablehook::LayRow(unsigned int row) {
	std::vector<std::vector<std::string>>& cells = laid[row];
	cells.assign(columns.size(), std::vector<std::string>());
	unsigned int lines = 1;
	for (unsigned int c = 0; c < columns.size() && c < rows[row].size(); c++) {
		const TableCell& cell = rows[row][c];
		if (cell.mark >= 0 || cell.tick >= 0)
			continue;
		const unsigned int width = (unsigned int)spans[c].size;
		for (const std::string& line : cell.lines) {
			if (Measure(line) <= width) {
				cells[c].push_back(line);
				continue;
			}
			if (!columns[c].wraps) {
				cells[c].push_back(Texthook::Fit(line, width, TABLE_FONT));
				continue;
			}
			// A word longer than the column is the one thing wrapping leaves
			// too long, so each piece is cut as well.
			std::vector<std::string> pieces = Texthook::Wrap(line, width, TABLE_FONT);
			const unsigned int most = columns[c].most;
			if (most > 0 && pieces.size() > most) {
				// With what would have been on the next line it is too long, and so is
				// cut with the mark that says there is more.
				pieces[most - 1] += " " + pieces[most];
				pieces.resize(most);
			}
			for (const std::string& piece : pieces)
				cells[c].push_back(Measure(piece) <= width ? piece : Texthook::Fit(piece, width, TABLE_FONT));
		}
		lines = (std::max)(lines, (unsigned int)cells[c].size());
	}
	rowHeights[row] = lines * TABLE_LINE_HEIGHT + 2 * TABLE_ROW_PADDING + TABLE_RULE;
}

void Tablehook::LayRows() {
	laid.assign(rows.size(), std::vector<std::vector<std::string>>());
	rowHeights.assign(rows.size(), 0);
	for (unsigned int row = 0; row < rows.size(); row++)
		LayRow(row);
	Order();
}

// What a cell is sorted by: the number it says, or all of its words.
static TableRows::Key KeyOf(const TableRow& row, unsigned int column) {
	if (column >= row.size())
		return TableRows::Key();
	const TableCell& cell = row[column];
	std::string text;
	for (const std::string& line : cell.lines)
		text += (text.empty() ? "" : " ") + line;
	return cell.numbered ? TableRows::Key(text, cell.number) : TableRows::Key(text);
}

bool Tablehook::IsFolded(unsigned int section) {
	return !foldingSuspended && folded.find(sections[section].label) != folded.end();
}

// A row picked and then folded away is let go of, not handed to a neighbour
// nobody chose.
void Tablehook::Order() {
	std::vector<unsigned int> sorted;
	if (sort.column >= 0 && sort.column < (int)columns.size()) {
		std::vector<TableRows::Key> keys;
		keys.reserve(rows.size());
		for (const TableRow& row : rows)
			keys.push_back(KeyOf(row, (unsigned int)sort.column));
		sorted = TableRows::Ordered(keys, sort.descending);
	} else {
		sorted.resize(rows.size());
		for (unsigned int i = 0; i < sorted.size(); i++)
			sorted[i] = i;
	}

	std::vector<bool> shut(sections.size());
	for (unsigned int section = 0; section < sections.size(); section++)
		shut[section] = IsFolded(section);
	lines = TableRows::Lines(sections, shut, sorted);

	heights.resize(lines.size());
	for (unsigned int place = 0; place < lines.size(); place++)
		heights[place] = lines[place].IsRow() ? rowHeights[lines[place].row] : HeaderHeight();
	if (TableRows::PlaceOf(lines, selected) < 0)
		selected = TableRows::Line();
	ClampScroll();
}

void Tablehook::SetFolded(unsigned int section, bool fold) {
	if (foldingSuspended || section >= sections.size())
		return;
	if (fold)
		folded.insert(sections[section].label);
	else
		folded.erase(sections[section].label);
	Order();
	RevealSelected();
}

void Tablehook::FoldAll() {
	Lock();
	for (const TableSection& section : sections)
		folded.insert(section.label);
	Order();
	Unlock();
}

void Tablehook::SetFoldingSuspended(bool suspend) {
	if (suspend == foldingSuspended)
		return;
	Lock();
	foldingSuspended = suspend;
	Order();
	RevealSelected();
	Unlock();
}

// A row picked that can be seen is still seen at the new size, as where picking it
// opens something under the table.
void Tablehook::SetSize(unsigned int newXSize, unsigned int newYSize) {
	Lock();
	const bool widthChanged = newXSize != xSize;
	const int picked = TableRows::PlaceOf(lines, selected);
	const bool inView = picked >= (int)scrollTop && picked < (int)GetLastVisibleRow();
	xSize = newXSize;
	ySize = newYSize;
	if (widthChanged) {
		LayColumns();
		LayRows();
	}
	ClampScroll();
	if (inView)
		RevealSelected();
	Unlock();
}

void Tablehook::SetColumns(const std::vector<TableColumn>& newColumns) {
	Lock();
	columns = newColumns;
	if (sort.column >= (int)columns.size())
		sort = TableRows::Sort();
	LayColumns();
	LayRows();
	Unlock();
}

// Whether there are sections decides how far in the columns start.
void Tablehook::SetRows(const std::vector<TableRow>& newRows,
		const std::vector<TableSection>& newSections) {
	Lock();
	const bool wasSectioned = !sections.empty();
	rows = newRows;
	sections = newSections;
	selected = TableRows::Line();
	pressedLine = TableRows::Line();
	pressedAction = false;
	pressedTick = -1;
	if (wasSectioned != !sections.empty())
		LayColumns();
	LayRows();
	Unlock();
}

void Tablehook::SetRowAction(Icons::Kind icon, std::function<void(int)> handler) {
	Lock();
	hasRowAction = true;
	rowActionIcon = icon;
	onRowAction = handler;
	LayColumns();
	LayRows();
	Unlock();
}

void Tablehook::SetRowTicked(int row, bool on) {
	Lock();
	if (row >= 0 && row < (int)rows.size())
		for (TableCell& cell : rows[row])
			if (cell.tick >= 0)
				cell.tick = on ? 1 : 0;
	Unlock();
}

bool Tablehook::HasTick(int row) {
	if (row < 0 || row >= (int)rows.size())
		return false;
	for (const TableCell& cell : rows[row])
		if (cell.tick >= 0 && !cell.fixed)
			return true;
	return false;
}

bool Tablehook::TickSelected() {
	Lock();
	const int row = selected.row;
	const bool ticks = HasTick(row) && onTicked;
	if (ticks) {
		std::function<void(int)> told = onTicked;
		Post([told, row]() { told(row); });
	}
	Unlock();
	return ticks;
}

// The rows are read from the top in their new order: where the view was says
// nothing about where anything now is.
void Tablehook::SetSort(const TableRows::Sort& by) {
	Lock();
	sort = by.column < (int)columns.size() ? by : TableRows::Sort();
	scrollTop = 0;
	Order();
	Unlock();
}

unsigned int Tablehook::VisibleRows() {
	return TableRows::Fitting(heights, scrollTop, BodyHeight());
}

unsigned int Tablehook::GetLastVisibleRow() {
	return scrollTop + VisibleRows();
}

unsigned int Tablehook::GetMaxScrollTop() {
	return TableRows::LastStart(heights, BodyHeight());
}

void Tablehook::ClampScroll() {
	scrollTop = (std::min)(scrollTop, GetMaxScrollTop());
}

void Tablehook::SetScrollTop(unsigned int row) {
	Lock();
	scrollTop = (std::min)(row, GetMaxScrollTop());
	Unlock();
}

void Tablehook::Scroll(int rowDelta) {
	Lock();
	const int target = (int)scrollTop + rowDelta;
	scrollTop = (std::min)((unsigned int)(std::max)(target, 0), GetMaxScrollTop());
	Unlock();
}

void Tablehook::RevealSelected() {
	const int place = TableRows::PlaceOf(lines, selected);
	if (place >= 0)
		scrollTop = TableRows::Reveal(heights, scrollTop, BodyHeight(), (unsigned int)place);
}

void Tablehook::SetSelectedRow(int row) {
	Lock();
	selected = TableRows::Line();
	if (row >= 0 && row < (int)rows.size()) {
		int section = -1;
		for (unsigned int each = 0; each < sections.size() && (int)sections[each].first <= row; each++)
			section = (int)each;
		selected = TableRows::Line(section, row);
		if (TableRows::PlaceOf(lines, selected) < 0)
			selected = TableRows::Line(section, -1);
	}
	RevealSelected();
	Unlock();
}

void Tablehook::SelectFirstRow() {
	Lock();
	selected = lines.empty() ? TableRows::Line() : lines.front();
	for (const TableRows::Line& line : lines) {
		if (line.IsRow()) {
			selected = line;
			break;
		}
	}
	RevealSelected();
	Unlock();
}

// Counted in lines on screen, so a folded section costs one line of travel.
// With nothing picked it starts from the edge of the view being left, which is
// a line the user can see.
void Tablehook::MoveSelection(int delta) {
	if (lines.empty() || delta == 0)
		return;
	const int place = TableRows::PlaceOf(lines, selected);
	int target = place + delta;
	if (place < 0) {
		const unsigned int visible = VisibleRows();
		target = (int)scrollTop + (delta > 0 || visible == 0 ? 0 : (int)visible - 1);
	}
	target = (std::max)(0, (std::min)(target, (int)lines.size() - 1));
	selected = lines[target];
	RevealSelected();
}

int Tablehook::GetHoveredRow() {
	const unsigned int x = (unsigned int)Hook::GetMouseX(), y = (unsigned int)Hook::GetMouseY();
	if (!IsActive() || draggingThumb || IsCoveredAt(x, y))
		return -1;
	Lock();
	const int place = PlaceAt(x, y);
	const int row = place >= 0 ? lines[place].row : -1;
	Unlock();
	return row;
}

bool Tablehook::SelectKey(bool up, BYTE key) {
	if (!selects)
		return ScrollKey(up, key);
	const bool moves = key == VK_UP || key == VK_DOWN || key == VK_PRIOR || key == VK_NEXT ||
		key == VK_HOME || key == VK_END;
	const bool folds = !sections.empty() && (key == VK_LEFT || key == VK_RIGHT);
	if (!moves && !folds)
		return false;
	if (up)
		return true;

	Lock();
	// The keyboard ends on the heading and is not let go of, so folding and
	// opening are both in reach from wherever the last press left it.
	if (folds) {
		const int section = selected.section;
		if (section >= 0 && key == VK_LEFT) {
			selected = TableRows::Line(section, -1);
			SetFolded((unsigned int)section, true);
			RevealSelected();
		} else if (section >= 0 && selected.IsHeading()) {
			if (IsFolded((unsigned int)section))
				SetFolded((unsigned int)section, false);
			else
				MoveSelection(1);
		}
		Unlock();
		return true;
	}

	// A screenful less one line, so the line being read stays on screen.
	const int visible = (int)VisibleRows();
	const int page = visible > 1 ? visible - 1 : 1;
	switch (key) {
		case VK_UP:		MoveSelection(-1); break;
		case VK_DOWN:	MoveSelection(1); break;
		case VK_PRIOR:	MoveSelection(-page); break;
		case VK_NEXT:	MoveSelection(page); break;
		case VK_HOME:	selected = lines.empty() ? TableRows::Line() : lines.front(); RevealSelected(); break;
		case VK_END:	selected = lines.empty() ? TableRows::Line() : lines.back(); RevealSelected(); break;
	}
	Unlock();
	return true;
}

bool Tablehook::OnFocusKey(bool up, BYTE key) {
	if (!selects || (key != VK_RETURN && key != VK_SPACE))
		return SelectKey(up, key);
	if (up)
		return true;
	if (key == VK_SPACE && TickSelected())
		return true;

	Lock();
	const TableRows::Line line = selected;
	if (line.IsHeading()) {
		SetFolded((unsigned int)line.section, !IsFolded((unsigned int)line.section));
	} else if (line.IsRow()) {
		std::function<void(int)> told = onRowClicked ? onRowClicked :
			(hasRowAction && rowActionOffered ? onRowAction : nullptr);
		const int row = line.row;
		if (told)
			Post([told, row]() { told(row); });
	}
	Unlock();
	return true;
}

bool Tablehook::ScrollKey(bool up, BYTE key) {
	if (key != VK_UP && key != VK_DOWN && key != VK_PRIOR && key != VK_NEXT && key != VK_HOME &&
			key != VK_END)
		return false;
	if (up)
		return true;

	// A screenful less one row, so the row being read stays on screen.
	const int visible = (int)VisibleRows();
	const int page = visible > 1 ? visible - 1 : 1;
	switch (key) {
		case VK_UP:		Scroll(-1); break;
		case VK_DOWN:	Scroll(1); break;
		case VK_PRIOR:	Scroll(-page); break;
		case VK_NEXT:	Scroll(page); break;
		case VK_HOME:	SetScrollTop(0); break;
		case VK_END:	SetScrollTop(GetMaxScrollTop()); break;
	}
	return true;
}

// A heading answers over its column and half of the gap either side of it, so
// there is no dead strip between two headings that sort.
int Tablehook::HeaderAt(unsigned int x, unsigned int y) {
	if (y < GetY() || y >= GetY() + HeaderHeight() || x < GetX())
		return -1;
	const int along = (int)(x - GetX());
	for (unsigned int c = 0; c < spans.size(); c++) {
		if (columns[c].sorts && along >= spans[c].at - TABLE_COLUMN_GAP / 2 &&
				along < spans[c].at + spans[c].size + TABLE_COLUMN_GAP / 2)
			return (int)c;
	}
	return -1;
}

int Tablehook::PlaceAt(unsigned int x, unsigned int y) {
	const unsigned int top = GetY() + HeaderHeight();
	if (x < GetX() || x >= GetX() + ContentWidth() || y < top)
		return -1;
	return TableRows::At(heights, scrollTop, VisibleRows(), (int)(y - top));
}

// The whole height of the row answers, and half of the gap either side of the
// box's column.
int Tablehook::TickAt(unsigned int x, unsigned int y) {
	const int place = PlaceAt(x, y);
	const int row = place >= 0 ? lines[place].row : -1;
	if (row < 0)
		return -1;
	const int along = (int)(x - GetX());
	for (unsigned int c = 0; c < spans.size() && c < rows[row].size(); c++) {
		if (rows[row][c].tick >= 0 && !rows[row][c].fixed && along >= spans[c].at - TABLE_COLUMN_GAP / 2 &&
				along < spans[c].at + spans[c].size + TABLE_COLUMN_GAP / 2)
			return row;
	}
	return -1;
}

// The whole height of the row answers, at its far end, so that the mark is
// easier to hit than it is large.
bool Tablehook::InRowAction(unsigned int x, unsigned int y) {
	if (!hasRowAction || !rowActionOffered || !selected.IsRow())
		return false;
	const unsigned int right = GetX() + ContentWidth();
	if (x + RowAction::Width < right || x >= right)
		return false;
	const int place = PlaceAt(x, y);
	return place >= 0 && lines[place] == selected;
}

unsigned int Tablehook::ThumbHeight() {
	return Scrollbar::ThumbHeight(BodyHeight(), VisibleRows(), (unsigned int)heights.size(),
		HeaderHeight());
}

unsigned int Tablehook::ThumbTop() {
	return Scrollbar::ThumbTop(GetY() + HeaderHeight(), BodyHeight(), ThumbHeight(), scrollTop,
		GetMaxScrollTop());
}

bool Tablehook::InScrollbar(unsigned int x, unsigned int y) {
	if (GetMaxScrollTop() == 0)
		return false;
	return Scrollbar::InBar(x, y, GetX() + xSize - Scrollbar::Width(), GetY() + HeaderHeight(),
		BodyHeight());
}

void Tablehook::DragThumbTo(unsigned int mouseY) {
	const unsigned int max = GetMaxScrollTop();
	const unsigned int track = BodyHeight(), thumb = ThumbHeight();
	if (max == 0 || track <= thumb)
		return;
	const int top = (int)mouseY - thumbGrabOffset - (int)(GetY() + HeaderHeight());
	scrollTop = Scrollbar::ScrollForThumbTop(top, track - thumb, max);
}

bool Tablehook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	// Nothing is held once the button is up, wherever it came up.
	const int header = pressedHeader;
	const TableRows::Line line = pressedLine;
	const bool body = pressedBody, onAction = pressedAction;
	const int onTick = pressedTick;
	if (up) {
		pressedHeader = -1;
		pressedLine = TableRows::Line();
		pressedBody = false;
		pressedAction = false;
		pressedTick = -1;
	}
	if (up && draggingThumb) {
		Lock();
		draggingThumb = false;
		Unlock();
		return true;
	}
	if (!IsActive())
		return false;

	if (InScrollbar(x, y)) {
		if (!up) {
			Lock();
			const unsigned int thumbTop = ThumbTop(), thumbHeight = ThumbHeight();
			// Taking hold of the rail jumps the thumb to the cursor, held by
			// its middle.
			thumbGrabOffset = (y < thumbTop || y > thumbTop + thumbHeight) ?
				(int)(thumbHeight / 2) : (int)(y - thumbTop);
			draggingThumb = true;
			DragThumbTo(y);
			Unlock();
		}
		return true;
	}
	if (!InRange(x, y))
		return false;

	if (!up) {
		Lock();
		pressedHeader = HeaderAt(x, y);
		pressedBody = y >= GetY() + HeaderHeight();
		pressedAction = InRowAction(x, y);
		pressedTick = pressedAction ? -1 : TickAt(x, y);
		const int place = pressedAction || pressedTick >= 0 ? -1 : PlaceAt(x, y);
		pressedLine = place >= 0 ? lines[place] : TableRows::Line();
		Unlock();
		return true;
	}

	if (header >= 0 && header == HeaderAt(x, y)) {
		SetSort(TableRows::Next(sort, header));
		return true;
	}
	if (!body)
		return true;

	Lock();
	const int place = PlaceAt(x, y);
	if (onAction) {
		if (InRowAction(x, y) && onRowAction) {
			std::function<void(int)> told = onRowAction;
			const int row = selected.row;
			Post([told, row]() { told(row); });
		}
	} else if (onTick >= 0) {
		if (TickAt(x, y) == onTick && onTicked) {
			std::function<void(int)> told = onTicked;
			Post([told, onTick]() { told(onTick); });
		}
	} else if (place < 0) {
		// The room under the last row is still the table's, and a click there
		// lets go of what is picked, as a click on the row picked does.
		if (line == TableRows::Line())
			selected = TableRows::Line();
	} else if (lines[place] == line && line.IsHeading()) {
		SetFolded((unsigned int)line.section, !IsFolded((unsigned int)line.section));
	} else if (lines[place] == line) {
		if (selects) {
			selected = selected == line ? TableRows::Line() : line;
			RevealSelected();
		}
		if (onRowClicked) {
			std::function<void(int)> told = onRowClicked;
			const int row = line.row;
			Post([told, row]() { told(row); });
		}
	}
	Unlock();
	return true;
}

// The whole of the table answers to the wheel, its headings and the room under
// its last row with it, so the target does not shrink as the rows are narrowed.
bool Tablehook::OnMouseWheel(int notches, unsigned int x, unsigned int y) {
	if (!IsActive() || GetMaxScrollTop() == 0 || !InRange(x, y))
		return false;
	Scroll(-notches * (int)Scrollbar::WheelRows());
	return true;
}

void Tablehook::DrawHeader(int hovered) {
	const unsigned int textY = GetY() + TABLE_ROW_PADDING + TextInset(TABLE_FONT, TABLE_LINE_HEIGHT);
	const unsigned int arrowY = GetY() + TABLE_ROW_PADDING + (TABLE_LINE_HEIGHT - TABLE_ARROW_SIZE) / 2;
	for (unsigned int c = 0; c < columns.size(); c++) {
		const TableColumn& column = columns[c];
		if (column.header.empty())
			continue;
		const bool sorted = sort.column == (int)c;
		const unsigned int span = (unsigned int)spans[c].size;
		const unsigned int arrow = column.sorts ? TABLE_ARROW_SIZE + TABLE_ARROW_GAP : 0;
		const unsigned int kept = (column.align == Center ? 2 : 1) * arrow;
		const unsigned int room = span > kept ? span - kept : 0;
		const std::string label = Measure(column.header) <= room ? column.header :
			Texthook::Fit(column.header, room, TABLE_FONT);
		const unsigned int width = Measure(label);

		// The label stands where it would with no arrow, and the arrow in the
		// room kept for it: after the label, or ahead of one against the far
		// edge.
		unsigned int labelX = GetX() + spans[c].at;
		if (column.align == Right)
			labelX += span - width;
		else if (column.align == Center)
			labelX += (span - width) / 2;
		const unsigned int arrowX = column.align == Right ? labelX - arrow :
			labelX + width + TABLE_ARROW_GAP;

		TextColor color = Tokens::Text::Label;
		if (sorted)
			color = Tokens::Text::Selected;
		else if (column.sorts)
			color = hovered == (int)c ? Tokens::Text::ActionHover : Tokens::Text::Action;
		Texthook::Draw(labelX, textY, None, TABLE_FONT, color, "%s", label.c_str());
		if (sorted)
			Icons::Draw(sort.descending ? Icons::ChevronDown : Icons::ChevronUp, arrowX, arrowY,
				TABLE_ARROW_SIZE, Tokens::Fill::Accent);
	}
	Boxhook::Draw(GetX(), GetY() + HeaderHeight() - TABLE_RULE, ContentWidth(), TABLE_RULE,
		Tokens::Fill::Rule, BTNormal);
}

// Each line about as long as the others, as an empty panel's words are set.
void Tablehook::DrawEmpty() {
	const unsigned int width = ContentWidth() > 2 * TABLE_INSET ? ContentWidth() - 2 * TABLE_INSET : 0;
	const std::vector<std::string> lines = Texthook::WrapBalanced(emptyText, width, TABLE_FONT);
	const unsigned int tall = (unsigned int)lines.size() * TABLE_LINE_HEIGHT;
	unsigned int y = GetY() + HeaderHeight() + (BodyHeight() > tall ? (BodyHeight() - tall) / 2 : 0);
	for (const std::string& line : lines) {
		const unsigned int wide = Measure(line);
		Texthook::Draw(GetX() + TABLE_INSET + (width > wide ? (width - wide) / 2 : 0),
			y + TextInset(TABLE_FONT, TABLE_LINE_HEIGHT), None, TABLE_FONT, Tokens::Text::Muted, "%s",
			line.c_str());
		y += TABLE_LINE_HEIGHT;
	}
}

void Tablehook::DrawCell(unsigned int row, unsigned int column, unsigned int y, bool lit, bool chosen) {
	const TableCell& cell = rows[row][column];
	const Flex::Span& span = spans[column];
	const int align = columns[column].align;
	const unsigned int top = y + TABLE_ROW_PADDING;

	if (cell.tick >= 0) {
		const unsigned int x = GetX() + span.at + (span.size - CHECK_BOX_SIZE) / 2;
		const bool pointed = lit && IsHovered() &&
			TickAt((unsigned int)Hook::GetMouseX(), (unsigned int)Hook::GetMouseY()) == (int)row;
		Checkhook::DrawBox(x, top, cell.tick > 0, !cell.fixed, pointed);
		return;
	}
	if (cell.mark >= 0) {
		unsigned int x = GetX() + span.at;
		if (align == Right)
			x += span.size - TABLE_MARK_SIZE;
		else if (align == Center)
			x += (span.size - TABLE_MARK_SIZE) / 2;
		// The odd pixel goes above the mark, which sets it level with the small
		// letters of the cells beside it.
		Icons::Draw((Icons::Kind)cell.mark, x, top + (TABLE_LINE_HEIGHT - TABLE_MARK_SIZE + 1) / 2,
			TABLE_MARK_SIZE, lit ? Tokens::Fill::Lit : Tokens::Fill::Mark);
		return;
	}

	// A colour that only ranks a cell under its neighbours is too near the band
	// to be read on it. One that says something, as a rarity does, is kept.
	TextColor color = cell.color != Disabled ? cell.color : columns[column].color;
	if (chosen && (color == Tokens::Text::Muted || color == Tokens::Text::Value))
		color = Tokens::Text::Selected;
	const std::vector<std::string>& lines = laid[row][column];
	for (unsigned int line = 0; line < lines.size(); line++) {
		unsigned int x = GetX() + span.at;
		if (align == Right)
			x += span.size - Measure(lines[line]);
		else if (align == Center)
			x += (span.size - Measure(lines[line])) / 2;
		Texthook::Draw(x, top + line * TABLE_LINE_HEIGHT + TextInset(TABLE_FONT, TABLE_LINE_HEIGHT),
			None, TABLE_FONT, color, "%s", lines[line].c_str());
	}
}

// Drawn as GroupStyle says a heading that folds is: the marker, the label, and
// while it is folded how many rows it hides.
void Tablehook::DrawHeading(unsigned int section, unsigned int y, bool lit) {
	const unsigned int top = y + TABLE_ROW_PADDING;
	const unsigned int textY = top + TextInset(TABLE_FONT, TABLE_LINE_HEIGHT);
	const unsigned int x = GetX() + TABLE_INSET;
	const bool shut = IsFolded(section);

	// A table that cannot be folded does not offer to be. The label still
	// starts past the marker's column, so nothing moves.
	if (!foldingSuspended)
		Icons::Draw(GroupMarkerIcon(shut), x, top + (TABLE_LINE_HEIGHT - UI_GROUP_MARKER_SIZE + 1) / 2,
			UI_GROUP_MARKER_SIZE, Tokens::Fill::Mark);

	// The count is never cut, so the label has what it leaves.
	const std::string count = shut ?
		GroupCountText(TableRows::CountIn(sections, section, (unsigned int)rows.size())) : "";
	const unsigned int labelX = x + GroupLabelOffset();
	const unsigned int end = GetX() + ContentWidth() - TABLE_INSET;
	const unsigned int taken = count.empty() ? 0 : UI_GROUP_COUNT_GAP + Measure(count);
	const unsigned int room = end > labelX + taken ? end - labelX - taken : 0;
	const std::string& whole = sections[section].label;
	const std::string label = Measure(whole) <= room ? whole : Texthook::Fit(whole, room, TABLE_FONT);

	Texthook::Draw(labelX, textY, None, TABLE_FONT, lit ? Tokens::Text::HeadingHover : Tokens::Text::Heading,
		"%s", label.c_str());
	if (!count.empty())
		Texthook::Draw(labelX + Measure(label) + UI_GROUP_COUNT_GAP, textY, None, TABLE_FONT,
			Tokens::Text::Muted, "%s", count.c_str());
}

void Tablehook::OnDraw() {
	if (!IsActive()) {
		draggingThumb = false;
		pressedHeader = -1;
		pressedLine = TableRows::Line();
		pressedBody = false;
		pressedAction = false;
		pressedTick = -1;
		return;
	}

	Lock();
	// There is no mouse move event to hang a drag off, so the thumb catches up
	// with the cursor here, once a frame.
	if (draggingThumb)
		DragThumbTo(Hook::GetMouseY());
	ClampScroll();

	const unsigned int mouseX = (unsigned int)Hook::GetMouseX(), mouseY = (unsigned int)Hook::GetMouseY();
	const bool pointed = IsHovered() && !draggingThumb;
	DrawHeader(pointed ? HeaderAt(mouseX, mouseY) : -1);
	if (rows.empty() && !emptyText.empty())
		DrawEmpty();

	// A band behind the line picked, with the accent down the near edge of a
	// row, and a fainter one behind the row under the mouse where a click on it
	// does something, so the two are never taken for each other.
	const int hovered = pointed ? PlaceAt(mouseX, mouseY) : -1;
	const int picked = TableRows::PlaceOf(lines, selected);
	const unsigned int width = ContentWidth();
	unsigned int y = GetY() + HeaderHeight();
	const unsigned int last = GetLastVisibleRow();
	for (unsigned int place = scrollTop; place < last && place < lines.size(); place++) {
		const TableRows::Line& line = lines[place];
		const unsigned int tall = heights[place] - TABLE_RULE;
		const bool chosen = (int)place == picked;
		if (chosen)
			Boxhook::Draw(GetX(), y, width, tall, Tokens::Fill::Band, BTNormal);

		if (line.IsHeading()) {
			DrawHeading((unsigned int)line.section, y, chosen || (int)place == hovered);
		} else {
			const unsigned int row = (unsigned int)line.row;
			const bool lit = (int)place == hovered && LiftsRows();
			if (chosen)
				Boxhook::Draw(GetX(), y, TABLE_SELECTED_MARK, tall, Tokens::Fill::Accent, BTNormal);
			else if (lit)
				Boxhook::Draw(GetX(), y, width, tall, Tokens::Fill::Hover, BTNormal);
			for (unsigned int c = 0; c < columns.size() && c < rows[row].size(); c++)
				DrawCell(row, c, y, lit || chosen, chosen);
			// On the row's first line, where its cells start, however many
			// lines the row goes on for.
			if (chosen && hasRowAction && rowActionOffered)
				RowAction::Draw(rowActionIcon, GetX() + width, y, HeaderHeight() - TABLE_RULE,
					InRowAction(mouseX, mouseY));
		}
		y += heights[place];
		Linehook::DrawRows((int)GetX(), (int)(y - TABLE_RULE), width, TABLE_RULE, Tokens::Fill::Rule,
			TABLE_ROW_RULE_OPACITY);
	}

	if (GetMaxScrollTop() > 0) {
		const bool lit = draggingThumb || InScrollbar(mouseX, mouseY);
		Scrollbar::Draw(GetX() + xSize - Scrollbar::Width(), GetY() + HeaderHeight(), BodyHeight(),
			ThumbTop(), ThumbHeight(), lit);
	}
	Unlock();
}
