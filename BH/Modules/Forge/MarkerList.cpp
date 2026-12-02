#include "MarkerList.h"
#include <algorithm>
#include "../../Constants.h"
#include "../../D2Ptrs.h"
#include "../../Drawing/GroupStyle.h"
#include "../../Drawing/Atoms/Boxhook/Boxhook.h"
#include "../../Drawing/Atoms/Scrollbar/Scrollbar.h"
#include "../../Drawing/Atoms/Texthook/Texthook.h"

using namespace Drawing;

#define ML_ROW_TEXT_TOP		TextInset(Tokens::Type::Body, MM_ROW_HEIGHT)
static_assert(MM_ROW_HEIGHT >= MapIcon::ChestHeight + 4,
	"a row holds the game's sprite clear of its neighbours");

// The selected row's band reaches this far out past what is drawn on it, as a
// list's does, so the marker does not sit against the band's edge.
#define ML_ROW_INSET		2

// A row's marker is drawn in a column of its own, no larger than the row has
// room for, and the name starts after it. A marker that is only its line shows
// a short rule there, as the editor's icon list does for no icon. A group's
// fold marker stands in the same column, so a group's name starts where its
// rows' names would at its depth.
#define ML_ROW_ICON_CENTRE	10
#define ML_ROW_ICON_SIZE	4
#define ML_ROW_LABEL_LEFT	24
#define ML_ROW_NONE_HALF	4
#define ML_ROW_NONE_COLOR	Tokens::Fill::Mark
static_assert(UI_GROUP_NEST_STEP > MapIcon::ChestWidth / 2 + 1,
	"a row's sprite stands clear of its group's guide");

// Between a group's fold marker and its guide below it.
#define ML_GUIDE_GAP		Tokens::Space::XXS

// After the longest name, inside the band.
#define ML_LIST_PAD			8

// Between a name and the mark that says how its row is set, which stands
// against the band's right edge: a tick for on and a cross for off. Each is
// drawn a pixel at a time, since a line this short does not come out the same
// on both of its diagonals.
#define ML_STATE_GAP		6
#define ML_STATE_RIGHT		7
#define ML_STATE_WIDTH		8
#define ML_STATE_HEIGHT		7

namespace {
	const char* const TickMark[ML_STATE_HEIGHT] = {
		".......#",
		"......##",
		".....##.",
		"#...##..",
		"##.##...",
		".###....",
		"..#.....",
	};
	const char* const CrossMark[ML_STATE_HEIGHT] = {
		"........",
		"##...##.",
		".##.##..",
		"..###...",
		".##.##..",
		"##...##.",
		"........",
	};

	void DrawMark(const char* const* mark, unsigned int x, unsigned int y, unsigned int color) {
		for (unsigned int row = 0; row < ML_STATE_HEIGHT; row++)
			for (unsigned int column = 0; column < ML_STATE_WIDTH; column++)
				if (mark[row][column] == '#')
					Boxhook::Draw(x + column, y + row, 1, 1, color, BTNormal);
	}
}

// Gold for what can be clicked, white on a band for the one in hand, grey for a
// marker that draws nothing at all and for a caption, which is not to be clicked.
// A group is a heading, in the colours every heading that folds is drawn in.
#define ML_ROW_COLOR		Tokens::Text::Action
#define ML_ROW_HOVER		Tokens::Text::ActionHover
#define ML_ROW_SELECTED		Tokens::Text::Selected
#define ML_ROW_OFF			Tokens::Text::Muted
#define ML_GROUP_COLOR		Tokens::Text::Heading
#define ML_GROUP_HOVER		Tokens::Text::HeadingHover
#define ML_COUNT_COLOR		Tokens::Text::Muted
#define ML_CAPTION_COLOR	Tokens::Text::Muted
#define ML_EMPTY_COLOR		Tokens::Text::Muted
#define ML_ROW_BAND			Tokens::Fill::Band

#define ML_THUMB_MIN		8

MarkerListhook::MarkerListhook(HookGroup* group, unsigned int x, unsigned int y) :
		Hook(group, x, y), fittedWidth(0), refit(true), xSize(0), ySize(0), first(0),
		selected(-1), reveal(false), dragging(false), grabOffset(0) {
}

unsigned int MarkerListhook::RowHeight(const MarkerListRow& row) {
	return row.caption ? MM_CAPTION_HEIGHT : MM_ROW_HEIGHT;
}

// Where what a row draws starts, past the band's inset and the step for each
// group it is under.
unsigned int MarkerListhook::RowLeft(const MarkerListRow& row) {
	return ML_ROW_INSET + row.depth * UI_GROUP_NEST_STEP;
}

// What of a row's width its name does not get.
unsigned int MarkerListhook::TakenBeside(const MarkerListRow& row) {
	unsigned int taken = RowLeft(row) + (row.caption ? 0 : ML_ROW_LABEL_LEFT) + ML_LIST_PAD;
	if (row.state != MarkerListRow::Unstated)
		taken += ML_STATE_GAP + ML_STATE_WIDTH + ML_STATE_RIGHT - ML_LIST_PAD;
	return taken;
}

// Which rows are shown, from the folds or the search, and the view kept on
// them. The names are cut to fit as the list next draws, which is the thread
// that can measure them.
void MarkerListhook::Reshow() {
	std::vector<bool> closed(rows.size(), false), keep;
	if (Searching()) {
		std::vector<bool> found(rows.size(), false);
		for (unsigned int i = 0; i < rows.size(); i++)
			found[i] = !rows[i].caption && ListTree::Finds(rows[i].label, needle);
		keep = ListTree::Matching(nodes, found);
	} else {
		for (unsigned int i = 0; i < rows.size(); i++)
			closed[i] = rows[i].group && folded.count(rows[i].id) > 0;
	}
	shown = ListTree::Shown(nodes, closed, keep);
	refit = true;
	if (first > MaxFirst())
		first = MaxFirst();
}

void MarkerListhook::Refit(unsigned int width) {
	fitted.assign(shown.size(), std::string());
	counts.assign(shown.size(), std::string());
	countX.assign(shown.size(), 0);
	for (unsigned int place = 0; place < shown.size(); place++) {
		unsigned int index = shown[place];
		const MarkerListRow& row = rows[index];
		unsigned int taken = TakenBeside(row);
		if (row.group && !IsOpen(index))
			counts[place] = GroupCountText(ListTree::CountUnder(nodes, index));
		unsigned int countWidth = counts[place].empty() ? 0 : UI_GROUP_COUNT_GAP +
			(unsigned int)Texthook::GetTextSize(counts[place], Tokens::Type::Body).x;
		taken += countWidth;
		fitted[place] = Texthook::Fit(row.label, width > taken ? width - taken : 0,
			Tokens::Type::Body);
		if (!counts[place].empty())
			countX[place] = RowLeft(row) + ML_ROW_LABEL_LEFT + UI_GROUP_COUNT_GAP +
				(unsigned int)Texthook::GetTextSize(fitted[place], Tokens::Type::Body).x;
	}
	fittedWidth = width;
	refit = false;
}

void MarkerListhook::SetRows(const std::vector<MarkerListRow>& newRows) {
	Lock();
	if (!(newRows == rows)) {
		rows = newRows;
		nodes.clear();
		for (const MarkerListRow& row : rows)
			nodes.push_back(ListTree::Node(row.depth, row.group));
		Reshow();
	}
	Unlock();
}

void MarkerListhook::SetSize(unsigned int width, unsigned int height) {
	Lock();
	if (width != xSize || height != ySize) {
		xSize = width;
		ySize = height;
		if (first > MaxFirst())
			first = MaxFirst();
	}
	Unlock();
}

unsigned int MarkerListhook::GetNaturalXSize() {
	unsigned int widest = 0;
	Lock();
	for (const MarkerListRow& row : rows) {
		unsigned int text = (unsigned int)Texthook::GetTextSize(row.label, Tokens::Type::Body).x;
		unsigned int width = TakenBeside(row) + text;
		widest = (std::max)(widest, width);
	}
	Unlock();
	return widest;
}

unsigned int MarkerListhook::GetNaturalYSize() {
	unsigned int height = 0;
	Lock();
	for (const MarkerListRow& row : rows)
		height += RowHeight(row);
	Unlock();
	return height;
}

// The first place the list can start at and still end on its last row: the
// rows are whole, so it is counted back from the end.
unsigned int MarkerListhook::MaxFirst() const {
	unsigned int height = 0;
	for (unsigned int place = (unsigned int)shown.size(); place > 0; place--) {
		height += RowHeight(rows[shown[place - 1]]);
		if (height > ySize)
			return place;
	}
	return 0;
}

unsigned int MarkerListhook::VisibleCount() const {
	unsigned int height = 0, count = 0;
	for (unsigned int place = first; place < shown.size(); place++) {
		height += RowHeight(rows[shown[place]]);
		if (height > ySize)
			break;
		count++;
	}
	return count;
}

// The gutter is given up only by a list that scrolls, so one that holds a
// handful of markers is banded to its full width.
unsigned int MarkerListhook::RowWidth() const {
	unsigned int gutter = Scrolls() ? Scrollbar::GutterWidth() : 0;
	return xSize > gutter ? xSize - gutter : 0;
}

int MarkerListhook::IndexOf(int id) const {
	for (unsigned int i = 0; i < rows.size(); i++)
		if (!rows[i].caption && rows[i].id == id)
			return (int)i;
	return -1;
}

int MarkerListhook::PlaceOf(int index) const {
	if (index < 0)
		return -1;
	std::vector<unsigned int>::const_iterator at =
		std::lower_bound(shown.begin(), shown.end(), (unsigned int)index);
	return (at != shown.end() && *at == (unsigned int)index) ? (int)(at - shown.begin()) : -1;
}

unsigned int MarkerListhook::PlaceTop(unsigned int place) {
	unsigned int y = GetY();
	for (unsigned int i = first; i < place && i < shown.size(); i++)
		y += RowHeight(rows[shown[i]]);
	return y;
}

int MarkerListhook::PlaceAt(unsigned int x, unsigned int y) {
	if (x < GetX() || x >= GetX() + RowWidth() || y < GetY())
		return -1;
	unsigned int top = GetY(), count = VisibleCount();
	for (unsigned int place = first; place < first + count; place++) {
		unsigned int height = RowHeight(rows[shown[place]]);
		if (y < top + height)
			return (int)place;
		top += height;
	}
	return -1;
}

// The column a group's fold marker stands in, which takes a click as the marker.
// It takes none while a search holds every group open.
bool MarkerListhook::OnGroupMarker(unsigned int index, unsigned int x) {
	if (!rows[index].group || Searching())
		return false;
	unsigned int left = GetX() + RowLeft(rows[index]);
	return x >= left && x < left + ML_ROW_LABEL_LEFT;
}

bool MarkerListhook::IsOpen(unsigned int index) const {
	return rows[index].group && (Searching() || folded.count(rows[index].id) == 0);
}

// The pick does not stay on a row folded away: it moves up to the group.
void MarkerListhook::Fold(unsigned int index, bool fold) {
	if (!rows[index].group || Searching() || fold == !IsOpen(index))
		return;
	if (fold) {
		folded.insert(rows[index].id);
		int picked = IndexOf(selected);
		if (picked > (int)index && picked < (int)ListTree::End(nodes, index))
			selected = rows[index].id;
	} else {
		folded.erase(rows[index].id);
	}
	Reshow();
}

// Far enough for the picked row to be shown whole, and for a caption straight
// above it to come with it, so the first marker under a caption is not shown
// with nothing saying what it is. Every group the row is in is opened first.
void MarkerListhook::Reveal() {
	int index = IndexOf(selected);
	if (index < 0)
		return;
	reveal = false;
	if (!Searching()) {
		bool opened = false;
		for (int up = ListTree::Parent(nodes, (unsigned int)index); up >= 0;
				up = ListTree::Parent(nodes, (unsigned int)up))
			opened |= folded.erase(rows[up].id) > 0;
		if (opened)
			Reshow();
	}
	int place = PlaceOf(index);
	if (place < 0)
		return;
	unsigned int from = (unsigned int)place;
	if (from > 0 && rows[shown[from - 1]].caption)
		from--;
	if (from < first) {
		first = from;
	} else {
		while (first < (unsigned int)place && (unsigned int)place >= first + VisibleCount())
			first++;
	}
	if (first > MaxFirst())
		first = MaxFirst();
}

int MarkerListhook::GetSelected() {
	return selected;
}

void MarkerListhook::SetSelected(int id) {
	Lock();
	selected = id;
	reveal = true;
	Unlock();
}

void MarkerListhook::MoveSelection(int delta) {
	Lock();
	int place = PlaceOf(IndexOf(selected));
	int step = delta < 0 ? -1 : 1;
	int left = delta < 0 ? -delta : delta;
	int found = place;
	for (int i = place + step; place >= 0 && i >= 0 && i < (int)shown.size() && left > 0; i += step) {
		if (rows[shown[i]].caption)
			continue;
		found = i;
		left--;
	}
	if (place < 0) {
		found = -1;
		for (unsigned int i = 0; i < shown.size() && found < 0; i++)
			if (!rows[shown[i]].caption)
				found = (int)i;
	}
	if (found >= 0) {
		selected = rows[shown[found]].id;
		reveal = true;
	}
	Unlock();
}

void MarkerListhook::SelectFirst() {
	Lock();
	for (unsigned int place = 0; place < shown.size(); place++) {
		if (rows[shown[place]].caption)
			continue;
		selected = rows[shown[place]].id;
		reveal = true;
		break;
	}
	Unlock();
}

void MarkerListhook::SelectLast() {
	Lock();
	for (unsigned int place = (unsigned int)shown.size(); place > 0; place--) {
		if (rows[shown[place - 1]].caption)
			continue;
		selected = rows[shown[place - 1]].id;
		reveal = true;
		break;
	}
	Unlock();
}

void MarkerListhook::StepOut() {
	Lock();
	int index = IndexOf(selected);
	if (index >= 0) {
		int up = ListTree::Parent(nodes, (unsigned int)index);
		if (rows[index].group && IsOpen((unsigned int)index) && !Searching()) {
			Fold((unsigned int)index, true);
		} else if (up >= 0) {
			selected = rows[up].id;
			reveal = true;
		}
	}
	Unlock();
}

void MarkerListhook::StepIn() {
	Lock();
	int index = IndexOf(selected);
	if (index >= 0 && rows[index].group) {
		int place = PlaceOf(index);
		if (!IsOpen((unsigned int)index)) {
			Fold((unsigned int)index, false);
		} else if (place >= 0 && place + 1 < (int)shown.size() &&
				shown[place + 1] < ListTree::End(nodes, (unsigned int)index)) {
			selected = rows[shown[place + 1]].id;
			reveal = true;
		}
	}
	Unlock();
}

bool MarkerListhook::IsFolded(int id) {
	Lock();
	bool is = folded.count(id) > 0;
	Unlock();
	return is;
}

void MarkerListhook::SetFolded(int id, bool fold) {
	Lock();
	bool changed = fold ? folded.insert(id).second : folded.erase(id) > 0;
	if (changed)
		Reshow();
	Unlock();
}

void MarkerListhook::SetSearch(const std::string& typed) {
	Lock();
	std::string next = ListTree::Needle(typed);
	if (next != needle) {
		needle = next;
		first = 0;
		Reshow();
		reveal = true;
	}
	Unlock();
}

void MarkerListhook::SetEmptyText(const std::string& text) {
	Lock();
	emptyText = text;
	Unlock();
}

unsigned int MarkerListhook::GetFoundCount() {
	unsigned int count = 0;
	Lock();
	for (unsigned int index : shown)
		if (!rows[index].caption && !rows[index].group)
			count++;
	Unlock();
	return count;
}

int MarkerListhook::GetHoveredRow() {
	if (!IsActive())
		return -1;
	unsigned int x = Hook::GetMouseX(), y = Hook::GetMouseY();
	if (IsCoveredAt(x, y))
		return -1;
	Lock();
	int place = PlaceAt(x, y);
	int index = place < 0 ? -1 : (int)shown[place];
	Unlock();
	return index;
}

bool MarkerListhook::GetRowBox(unsigned int index, unsigned int& x, unsigned int& y,
		unsigned int& width, unsigned int& height) {
	Lock();
	int place = PlaceOf((int)index);
	bool inView = place >= (int)first && place < (int)(first + VisibleCount());
	if (inView) {
		x = GetX();
		y = PlaceTop((unsigned int)place);
		width = RowWidth();
		height = RowHeight(rows[index]);
	}
	Unlock();
	return inView;
}

const MarkerListRow* MarkerListhook::GetRow(unsigned int index) {
	return index < rows.size() ? &rows[index] : NULL;
}

unsigned int MarkerListhook::ThumbHeight() {
	return Scrollbar::ThumbHeight(ySize, VisibleCount(), (unsigned int)shown.size(),
		ML_THUMB_MIN);
}

unsigned int MarkerListhook::ThumbTop() {
	return Scrollbar::ThumbTop(GetY(), ySize, ThumbHeight(), first, MaxFirst());
}

bool MarkerListhook::InBar(unsigned int x, unsigned int y) {
	return Scrolls() && Scrollbar::InBar(x, y, GetX() + xSize - Scrollbar::Width(),
		GetY(), ySize);
}

bool MarkerListhook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (up && dragging) {
		Lock();
		dragging = false;
		Unlock();
		return true;
	}
	if (!IsActive())
		return false;

	Lock();
	if (InBar(x, y)) {
		// The thumb is taken where it was pressed; the rail either side of it
		// moves the list a screenful that way, then follows the mouse.
		if (!up) {
			unsigned int thumbTop = ThumbTop(), thumbHeight = ThumbHeight();
			if (y >= thumbTop && y <= thumbTop + thumbHeight) {
				grabOffset = (int)(y - thumbTop);
			} else {
				int page = (std::max)(1, (int)VisibleCount() - 1);
				int moved = (int)first + (y < thumbTop ? -page : page);
				first = (unsigned int)(std::min)((std::max)(moved, 0), (int)MaxFirst());
				grabOffset = (int)(ThumbHeight() / 2);
			}
			dragging = true;
		}
		Unlock();
		return true;
	}

	int place = PlaceAt(x, y);
	if (place < 0) {
		Unlock();
		return false;
	}
	// The press is taken so the release comes back here, where the pick or the
	// fold is made.
	unsigned int index = shown[place];
	if (up && OnGroupMarker(index, x))
		Fold(index, IsOpen(index));
	else if (up && !rows[index].caption)
		selected = rows[index].id;
	Unlock();
	return true;
}

bool MarkerListhook::OnMouseWheel(int notches, unsigned int x, unsigned int y) {
	if (!IsActive())
		return false;
	if (x < GetX() || x >= GetX() + xSize || y < GetY() || y >= GetY() + ySize)
		return false;
	Lock();
	bool scrolls = Scrolls();
	if (scrolls) {
		int moved = (int)first - notches * (int)Scrollbar::WheelRows();
		first = (unsigned int)(std::min)((std::max)(moved, 0), (int)MaxFirst());
	}
	Unlock();
	return scrolls;
}

// The guide of every group the row is under, down the whole of the row, and
// where the row is an open group with rows shown under it, its own guide from
// under its marker.
void MarkerListhook::DrawGuides(unsigned int place, unsigned int y, int lit) {
	unsigned int index = shown[place];
	const MarkerListRow& row = rows[index];
	unsigned int height = RowHeight(row);
	for (int up = ListTree::Parent(nodes, index); up >= 0;
			up = ListTree::Parent(nodes, (unsigned int)up))
		DrawGroupGuide(GetX() + RowLeft(rows[up]) + ML_ROW_ICON_CENTRE, y, height, up == lit);

	bool holds = place + 1 < shown.size() && shown[place + 1] < ListTree::End(nodes, index);
	if (!row.group || !holds)
		return;
	unsigned int top = MM_ROW_HEIGHT / 2 + UI_GROUP_MARKER_SIZE / 2 + 1 + ML_GUIDE_GAP;
	DrawGroupGuide(GetX() + RowLeft(row) + ML_ROW_ICON_CENTRE, y + top, height - top,
		(int)index == lit);
}

void MarkerListhook::DrawRow(unsigned int place, unsigned int y, unsigned int width,
		bool hovered, bool markerHovered) {
	unsigned int index = shown[place];
	const MarkerListRow& row = rows[index];
	unsigned int left = GetX() + RowLeft(row);
	if (row.caption) {
		Texthook::Draw(left, y + MM_CAPTION_TEXT_TOP, None, Tokens::Type::Body,
			ML_CAPTION_COLOR, "%s", fitted[place].c_str());
		return;
	}

	bool chosen = (row.id == selected);
	if (chosen)
		Boxhook::Draw(GetX(), y, width, MM_ROW_HEIGHT, ML_ROW_BAND, BTNormal);

	int iconX = (int)left + ML_ROW_ICON_CENTRE;
	int centreY = (int)y + MM_ROW_HEIGHT / 2;
	if (row.group) {
		// Centred where a marker's icon is, on the row's middle pixel.
		DrawGroupMarker(iconX - UI_GROUP_MARKER_SIZE / 2, centreY - UI_GROUP_MARKER_SIZE / 2,
			UI_GROUP_MARKER_SIZE, !IsOpen(index),
			markerHovered ? Tokens::Fill::Lit : Tokens::Fill::Mark);
	} else if (row.plain) {
		// Nothing stands ahead of its name.
	} else if (!row.style.DrawsIcon()) {
		// A box, which every renderer draws to the same pixels, as it does not
		// a line.
		Boxhook::Draw(iconX - ML_ROW_NONE_HALF, centreY, 2 * ML_ROW_NONE_HALF + 1, 1,
			ML_ROW_NONE_COLOR, BTNormal);
	} else {
		unsigned int size = (std::min)(row.style.size, (unsigned int)ML_ROW_ICON_SIZE);
		MapIcon::Draw(row.style.Icon(), size, iconX, centreY, row.style.Look());
	}

	TextColor color = row.group ? ML_GROUP_COLOR : ML_ROW_COLOR;
	if (chosen)
		color = ML_ROW_SELECTED;
	else if (hovered)
		color = row.group ? ML_GROUP_HOVER : ML_ROW_HOVER;
	else if (row.state == MarkerListRow::Off || row.muted)
		color = ML_ROW_OFF;
	else if (!row.plain && !row.style.Draws() && row.state == MarkerListRow::Unstated)
		color = ML_ROW_OFF;
	Texthook::Draw(left + ML_ROW_LABEL_LEFT, y + ML_ROW_TEXT_TOP, None, Tokens::Type::Body,
		color, "%s", fitted[place].c_str());
	if (!counts[place].empty())
		Texthook::Draw(GetX() + countX[place], y + ML_ROW_TEXT_TOP, None, Tokens::Type::Body,
			ML_COUNT_COLOR, "%s", counts[place].c_str());

	if (row.state == MarkerListRow::Unstated)
		return;
	bool on = row.state == MarkerListRow::On;
	DrawMark(on ? TickMark : CrossMark, GetX() + width - ML_STATE_RIGHT - ML_STATE_WIDTH,
		y + (MM_ROW_HEIGHT - ML_STATE_HEIGHT) / 2, on ? Tokens::Fill::Success : Tokens::Fill::Inactive);
}

void MarkerListhook::OnDraw() {
	if (!IsActive()) {
		dragging = false;
		return;
	}
	Lock();
	if (reveal)
		Reveal();
	// There is no mouse move event to hang a drag off, so the thumb catches up
	// with the cursor here, once per frame.
	if (dragging && Scrolls()) {
		unsigned int travel = ySize > ThumbHeight() ? ySize - ThumbHeight() : 0;
		int top = (int)Hook::GetMouseY() - grabOffset - (int)GetY();
		first = Scrollbar::ScrollForThumbTop(top, travel, MaxFirst());
	}

	unsigned int width = RowWidth();
	if (refit || fittedWidth != width)
		Refit(width);

	if (shown.empty() && !rows.empty() && !emptyText.empty()) {
		std::string said = Texthook::Fit(emptyText, width > 2 * ML_ROW_INSET ?
			width - 2 * ML_ROW_INSET : 0, Tokens::Type::Body);
		Texthook::Draw(GetX() + ML_ROW_INSET, GetY() + ML_ROW_TEXT_TOP, None,
			Tokens::Type::Body, ML_EMPTY_COLOR, "%s", said.c_str());
	}

	// The group whose guide is lit: the one picked, or the one the row picked is in.
	int picked = IndexOf(selected);
	int lit = picked < 0 ? -1 : rows[picked].group ? picked :
		ListTree::Parent(nodes, (unsigned int)picked);

	unsigned int mouseX = Hook::GetMouseX(), mouseY = Hook::GetMouseY();
	int hovered = IsCoveredAt(mouseX, mouseY) ? -1 : PlaceAt(mouseX, mouseY);
	unsigned int y = GetY(), count = VisibleCount();
	for (unsigned int place = first; place < first + count; place++) {
		bool over = (int)place == hovered;
		DrawRow(place, y, width, over, over && OnGroupMarker(shown[place], mouseX));
		DrawGuides(place, y, lit);
		y += RowHeight(rows[shown[place]]);
	}

	if (Scrolls()) {
		bool litBar = dragging || InBar(mouseX, mouseY);
		Scrollbar::Draw(GetX() + xSize - Scrollbar::Width(), GetY(), ySize, ThumbTop(),
			ThumbHeight(), litBar);
	}
	Unlock();
}
