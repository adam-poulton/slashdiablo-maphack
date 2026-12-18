#include "MarkerList.h"
#include <algorithm>
#include <cstdlib>
#include "../../Common.h"
#include "../../Constants.h"
#include "../../D2Ptrs.h"
#include "../../Drawing/GroupStyle.h"
#include "../../Drawing/RowAction.h"
#include "../../Drawing/Atoms/Boxhook/Boxhook.h"
#include "../../Drawing/Atoms/Framehook/Framehook.h"
#include "../../Drawing/Atoms/Scrollbar/Scrollbar.h"
#include "../../Drawing/Atoms/Texthook/Texthook.h"
#include "../../Drawing/Molecules/Checkhook/Checkhook.h"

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
// rows' names would at its depth. A list with neither in any row has no such
// column, and its names start at the inset of its own.
#define ML_ROW_ICON_CENTRE	10
#define ML_ROW_ICON_SIZE	4
#define ML_ROW_LABEL_LEFT	24
#define ML_PLAIN_LABEL_LEFT	Tokens::Space::XS
#define ML_RENAME_GAP		Tokens::Space::XXS
#define ML_ROW_NONE_HALF	4
#define ML_ROW_NONE_COLOR	Tokens::Fill::Mark
static_assert(UI_GROUP_NEST_STEP > MapIcon::ChestWidth / 2 + 1,
	"a row's sprite stands clear of its group's guide");

// The columns the handles and the tick boxes stand in, in a list that has any,
// ahead of everything but the captions however deep a row is, so that which are
// on reads straight down the list. The handles' is kept clear while none is drawn,
// so that a row does not move as it is pointed at. It ends ML_HANDLE_GAP short of
// the widest thing a row at no depth draws first. Where that is a mark it starts
// ML_MARK_LEAD into the row's own room: the diamond and the crosses, the widest
// shapes, cover ML_ROW_ICON_REACH either side of their centre at ML_ROW_ICON_SIZE.
#define ML_HANDLE_GAP		Tokens::Space::XXS
#define ML_HANDLE_COLUMN	(RowCarry::HandleInset + RowCarry::HandleSize + ML_HANDLE_GAP)
#define ML_ROW_ICON_REACH	8
#define ML_MARK_LEAD		(ML_ROW_ICON_CENTRE - ML_ROW_ICON_REACH)
static_assert(ML_ROW_NONE_HALF <= ML_ROW_ICON_REACH && UI_GROUP_MARKER_SIZE / 2 <= ML_ROW_ICON_REACH &&
	MapIcon::ChestWidth / 2 + 1 <= ML_ROW_ICON_REACH,
	"no mark reaches further ahead of its column's centre than the widest shape");
#define ML_BOX_GAP			Tokens::Space::XXS
#define ML_BOX_COLUMN		(CHECK_BOX_SIZE + ML_BOX_GAP)

// What a double click may wander between its two presses, either way.
#define ML_DOUBLE_REACH		4

// Between a group's fold marker and its guide below it.
#define ML_GUIDE_GAP		Tokens::Space::XXS

// After the longest name, inside the band.
#define ML_LIST_PAD			8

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
		Hook(group, x, y), fittedWidth(0), showing(ShowAll), staying(-1), foundCount(0), xSize(0), ySize(0), first(0),
		selected(-1), reveal(false), dragging(false), grabOffset(0), handles(false),
		boxes(false), marks(false),
		pressed(-1), pressX(0), pressY(0), carrying(false), carried(false), grabX(0), grabY(0), overList(false),
		scrolledAt(0), lands(false), landing(), hasMoved(false), moved(),
		pressedPart(OnRow), pressedOn(-1), toSwitch(-1), toRemove(-1),
		renaming(-1), renameDropped(false), toRename(-1), renamed(-1), clickedOn(-1), clickedAt(0),
		doubled(false), menus(false), menuPressed(-1), menuFor(-1), menuX(0), menuY(0) {
	// Beside the list in its group, which is what draws it, over the list, and what
	// deletes it.
	renameBox = new Inputhook(group, 0, 0, 0, "");
	renameBox->SetCompact(true);
	renameBox->SetActive(false);
	renameBox->SetOnSubmit([this]() { renameBox->SetFocused(false); });
}

unsigned int MarkerListhook::RowHeight(const MarkerListRow& row) {
	return row.caption ? MM_CAPTION_HEIGHT : MM_ROW_HEIGHT;
}

// Where a row's own room starts: the boxes' column, or with no boxes what the row
// draws. Past the handles it is as near them as leaves the gap ahead of the first
// thing drawn, which a mark's lead or a name's inset is part of.
unsigned int MarkerListhook::BoxLeft() const {
	if (!handles)
		return ML_ROW_INSET;
	const unsigned int lead = boxes ? 0 : marks ? ML_MARK_LEAD : ML_PLAIN_LABEL_LEFT;
	return ML_HANDLE_COLUMN - lead;
}

// Where what a row draws starts, past the band's inset, the handles, the boxes and
// the step for each group it is under.
unsigned int MarkerListhook::RowLeft(const MarkerListRow& row) const {
	return (row.caption ? ML_ROW_INSET : BoxLeft() + (boxes ? ML_BOX_COLUMN : 0)) +
		row.depth * UI_GROUP_NEST_STEP;
}

unsigned int MarkerListhook::LabelLeft() const {
	return marks ? ML_ROW_LABEL_LEFT : ML_PLAIN_LABEL_LEFT;
}

// What of a row's width its name does not get.
unsigned int MarkerListhook::TakenBeside(const MarkerListRow& row) const {
	return RowLeft(row) + (row.caption ? 0 : LabelLeft()) +
		(row.removable ? RowAction::Width : ML_LIST_PAD);
}

// Which rows are shown, from the folds, the search and what the list is narrowed
// to, and the view kept on them. A name is cut to fit as its row next draws, which is the thread that can
// measure it.
void MarkerListhook::Reshow() {
	std::vector<bool> closed(rows.size(), false);
	kept.clear();
	if (Narrowed()) {
		std::vector<bool> found(rows.size(), false);
		for (unsigned int i = 0; i < rows.size(); i++)
			found[i] = !rows[i].caption && ListTree::Finds(rows[i].label, needle);
		kept = ListTree::Matching(nodes, found);
		if (showing != ShowAll) {
			for (unsigned int i = 0; i < rows.size(); i++)
				found[i] = kept[i] && !rows[i].caption && !rows[i].group &&
					rows[i].InUse() == (showing == ShowInUse);
			kept = ListTree::Matching(nodes, found);
		}
	}
	foundCount = 0;
	for (unsigned int i = 0; i < rows.size(); i++)
		if (!rows[i].caption && !rows[i].group && (kept.empty() || kept[i]))
			foundCount++;
	const int stays = Narrowed() ? IndexOf(staying) : -1;
	if (stays >= 0)
		ListTree::Keep(nodes, kept, (unsigned int)stays);
	if (!Searching())
		for (unsigned int i = 0; i < rows.size(); i++)
			closed[i] = rows[i].group && folded.count(rows[i].id) > 0;
	shown = ListTree::Shown(nodes, closed, kept);
	fits.assign(shown.size(), Fit());
	if (first > MaxFirst())
		first = MaxFirst();
}

const MarkerListhook::Fit& MarkerListhook::Fitted(unsigned int place) {
	Fit& fit = fits[place];
	if (fit.made)
		return fit;
	const unsigned int index = shown[place], width = fittedWidth;
	const MarkerListRow& row = rows[index];
	unsigned int taken = TakenBeside(row);
	if (row.group && !IsOpen(index)) {
		fit.count = GroupCountText(ListTree::CountUnder(nodes, index, kept));
		taken += UI_GROUP_COUNT_GAP +
			(unsigned int)Texthook::GetTextSize(fit.count, Tokens::Type::Body).x;
	}
	fit.name = Texthook::Fit(row.label, width > taken ? width - taken : 0, Tokens::Type::Body);
	if (!fit.count.empty())
		fit.countX = RowLeft(row) + LabelLeft() + UI_GROUP_COUNT_GAP +
			(unsigned int)Texthook::GetTextSize(fit.name, Tokens::Type::Body).x;
	fit.made = true;
	return fit;
}

void MarkerListhook::SetRows(const std::vector<MarkerListRow>& newRows) {
	Lock();
	if (!(newRows == rows)) {
		rows = newRows;
		nodes.clear();
		handles = boxes = marks = false;
		for (const MarkerListRow& row : rows) {
			nodes.push_back(ListTree::Node(row.depth, row.group));
			handles |= row.movable;
			boxes |= row.boxed;
			marks |= !row.caption && (row.group || !row.plain);
		}
		// Found among the rows there were, and found again as the list next draws.
		lands = false;
		Reshow();
	}
	Unlock();
}

void MarkerListhook::SetRow(const MarkerListRow& row) {
	Lock();
	const int index = IndexOf(row.id);
	if (index >= 0 && !(rows[index] == row)) {
		const bool refound = (Searching() &&
			ListTree::Finds(rows[index].label, needle) != ListTree::Finds(row.label, needle)) ||
			(showing != ShowAll && rows[index].InUse() != row.InUse());
		rows[index] = row;
		const int place = PlaceOf(index);
		if (refound)
			Reshow();
		else if (place >= 0)
			fits[place] = Fit();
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

// Each part answers in the whole of the column it stands in, and the handle out to
// the edge of the list, as it is small and is all there is to drag by. A group's fold marker
// takes no click while a search holds every group open.
MarkerListhook::Part MarkerListhook::PartAt(unsigned int index, unsigned int x) {
	const MarkerListRow& row = rows[index];
	if (row.caption)
		return OnRow;
	const unsigned int box = GetX() + BoxLeft(), left = GetX() + RowLeft(row);
	if (row.boxed && x + ML_BOX_GAP >= box && x < box + ML_BOX_COLUMN)
		return OnBox;
	if (row.movable && !Narrowed() && x < GetX() + ML_HANDLE_COLUMN)
		return OnHandle;
	if (row.removable && row.id == selected && x + RowAction::Width >= GetX() + RowWidth())
		return OnCross;
	if (row.group && !Searching() && x >= left && x < left + ML_ROW_LABEL_LEFT)
		return OnMarker;
	return OnRow;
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

std::vector<ListDrag::Landing> MarkerListhook::LandingsOf(unsigned int index) const {
	if (Narrowed() || index >= rows.size() || !rows[index].movable)
		return {};
	std::vector<bool> movable;
	for (const MarkerListRow& row : rows)
		movable.push_back(row.movable);
	return ListDrag::Landings(nodes, movable, index);
}

void MarkerListhook::Move(unsigned int index, const ListDrag::Landing& to) {
	moved = { rows[index].id, to.parent < 0 ? -1 : rows[to.parent].id, to.at, index, to.before };
	hasMoved = true;
}

void MarkerListhook::MovePicked(int step) {
	Lock();
	const int index = IndexOf(selected);
	if (index >= 0) {
		const std::vector<ListDrag::Landing> landings = LandingsOf((unsigned int)index);
		const int to = ListDrag::Beside(landings, (unsigned int)index, step);
		if (to >= 0)
			Move((unsigned int)index, landings[to]);
	}
	Unlock();
}

bool MarkerListhook::TakeMove(MarkerListMove& move) {
	Lock();
	const bool had = hasMoved;
	hasMoved = false;
	if (had)
		move = moved;
	Unlock();
	return had;
}

bool MarkerListhook::SwitchPicked() {
	Lock();
	const int index = IndexOf(selected);
	const bool can = index >= 0 && rows[index].state != MarkerListRow::Unstated;
	if (can)
		toSwitch = selected;
	Unlock();
	return can;
}

bool MarkerListhook::RemovePicked() {
	Lock();
	const int index = IndexOf(selected);
	const bool can = index >= 0 && rows[index].removable;
	if (can)
		toRemove = selected;
	Unlock();
	return can;
}

bool MarkerListhook::TakeSwitch(int& id) {
	Lock();
	id = toSwitch;
	toSwitch = -1;
	Unlock();
	return id >= 0;
}

bool MarkerListhook::TakeRemove(int& id) {
	Lock();
	id = toRemove;
	toRemove = -1;
	Unlock();
	return id >= 0;
}

void MarkerListhook::Rename(int id) {
	Lock();
	toRename = id;
	Unlock();
}

bool MarkerListhook::TakeRename(int& id, std::string& name) {
	Lock();
	// A click elsewhere can be acted on before the list is next drawn.
	if (renaming >= 0 && !renameBox->IsFocused())
		EndRename();
	id = renamed;
	name = renamedTo;
	renamed = -1;
	Unlock();
	return id >= 0;
}

void MarkerListhook::CancelRename() {
	Lock();
	renameDropped = true;
	EndRename();
	toRename = renamed = -1;
	Unlock();
}

void MarkerListhook::EndRename() {
	if (renaming < 0)
		return;
	if (!renameDropped) {
		renamed = renaming;
		renamedTo = renameBox->GetText();
	}
	renaming = -1;
	renameBox->SetFocused(false);
	renameBox->SetActive(false);
}

bool MarkerListhook::InRenameBox(unsigned int x, unsigned int y) {
	return renaming >= 0 && renameBox->InRange(x, y);
}

// The box is over the name of its row, clear of the widest icon a row can have,
// and is done with once the caret leaves it or its row is out of view.
void MarkerListhook::FollowRename() {
	if (toRename >= 0) {
		const int index = IndexOf(toRename);
		if (index >= 0 && rows[index].nameable) {
			renaming = toRename;
			renameDropped = false;
			renameBox->SetText("%s", rows[index].name.c_str());
			renameBox->SetTextPos(0);
			renameBox->SetPlaceholder(rows[index].label);
			renameBox->SetActive(true);
			renameBox->SetFocused(true);
			renameBox->SelectAll();
		}
		toRename = -1;
	}
	if (renaming < 0)
		return;
	const int index = IndexOf(renaming), place = PlaceOf(index);
	if (!renameBox->IsFocused() || place < (int)first || place >= (int)(first + VisibleCount())) {
		EndRename();
		return;
	}
	const MarkerListRow& row = rows[index];
	const unsigned int left = RowLeft(row) + LabelLeft() - INPUT_PADDING_X +
		(marks ? ML_RENAME_GAP : 0);
	const unsigned int right = RowWidth() - (row.removable ? RowAction::Width : ML_ROW_INSET);
	renameBox->SetBaseX(GetBaseX() + left);
	renameBox->SetBaseY(GetBaseY() + PlaceTop((unsigned int)place) - GetY() + ML_ROW_TEXT_TOP -
		renameBox->GetTextInset());
	renameBox->SetXSize(right > left ? right - left : 0);
}

// Escape takes the caret out of the box as it is let go of, which keeps what is
// typed unless it is known by then that it was Escape.
bool MarkerListhook::OnKey(bool up, BYTE key, LPARAM lParam) {
	if (!up && key == VK_ESCAPE && renaming >= 0)
		renameDropped = true;
	return false;
}

void MarkerListhook::SetHasMenus(bool has) {
	Lock();
	menus = has;
	Unlock();
}

bool MarkerListhook::TakeMenu(int& id, unsigned int& x, unsigned int& y) {
	Lock();
	id = menuFor;
	x = menuX;
	y = menuY;
	menuFor = -1;
	Unlock();
	return id >= 0;
}

// Asked for as the button comes up: the press is what sends away a menu that is
// already up.
bool MarkerListhook::OnRightClick(bool up, unsigned int x, unsigned int y) {
	if (!IsActive() || !menus)
		return false;
	Lock();
	const int place = PlaceAt(x, y);
	const int over = place < 0 || carrying || rows[shown[place]].caption ? -1 : rows[shown[place]].id;
	if (!up) {
		menuPressed = over;
	} else {
		if (over >= 0 && over == menuPressed) {
			EndRename();
			selected = menuFor = over;
			menuX = x;
			menuY = y;
		}
		menuPressed = -1;
	}
	Unlock();
	return over >= 0;
}

void MarkerListhook::StartCarry() {
	const int place = PlaceOf(IndexOf(pressed));
	if (place < (int)first)
		return;
	grabX = RowCarry::GrabAlong(pressX - (int)GetX(), CopyWidth((unsigned int)place));
	copy.PickUp((int)GetX(), RowWidth());
	grabY = pressY - (int)PlaceTop((unsigned int)place);
	carrying = carried = true;
	lands = false;
	scrolledAt = 0;
	Overlays::Open(this);
}

void MarkerListhook::EndCarry() {
	pressed = -1;
	if (!carrying)
		return;
	carrying = false;
	lands = false;
	Overlays::Close(this);
}

void MarkerListhook::DismissOverlay() {
	Lock();
	EndCarry();
	Unlock();
}

// There is no mouse move event, so a row follows the cursor here, once a frame.
void MarkerListhook::FollowCarry() {
	if (pressed < 0)
		return;
	const int index = IndexOf(pressed);
	if (index < 0 || Narrowed()) {
		EndCarry();
		return;
	}
	const int x = Hook::GetMouseX(), y = Hook::GetMouseY();
	if (!carrying) {
		if (!RowCarry::HasMoved(x, y, pressX, pressY))
			return;
		StartCarry();
		if (!carrying)
			return;
	}

	const int top = (int)GetY(), bottom = (int)PlaceTop(first + VisibleCount());
	const int reach = RowCarry::Reach * MM_ROW_HEIGHT;
	lands = false;
	overList = x >= (int)GetX() && x < (int)(GetX() + xSize) &&
		y >= top - reach && y < top + (int)ySize + reach;
	if (!overList)
		return;
	const unsigned long long tick = BHGetTickCount();
	if ((y < top || y >= bottom) && tick - scrolledAt >= RowCarry::ScrollMs) {
		if (y < top && first > 0)
			first--;
		else if (y >= bottom && first < MaxFirst())
			first++;
		scrolledAt = tick;
	}
	Land((unsigned int)index, y - grabY + MM_ROW_HEIGHT / 2);
}

// The landing nearest the middle of the row as it is held, of the ones in view. A
// group that is folded is one place, its end, at the middle of its own row.
void MarkerListhook::Land(unsigned int index, int middle) {
	const std::vector<ListDrag::Landing> landings = LandingsOf(index);
	const int here = ListDrag::Here(landings, index);
	const unsigned int last = first + VisibleCount();
	int nearest = 0;
	for (unsigned int i = 0; i < landings.size(); i++) {
		const ListDrag::Landing& each = landings[i];
		const int parent = each.parent < 0 ? -1 : PlaceOf(each.parent);
		if (each.parent >= 0 && parent < 0)
			continue;
		int y;
		if (parent >= 0 && !IsOpen((unsigned int)each.parent)) {
			const bool end = i + 1 == landings.size() || landings[i + 1].parent != each.parent;
			if (!end || parent < (int)first || parent >= (int)last)
				continue;
			y = (int)PlaceTop((unsigned int)parent) + MM_ROW_HEIGHT / 2;
		} else {
			const unsigned int place = (unsigned int)(std::lower_bound(shown.begin(), shown.end(),
				each.before) - shown.begin());
			if (place < first || place > last)
				continue;
			y = (int)PlaceTop(place);
		}
		const int away = y < middle ? middle - y : y - middle;
		if (!lands || away < nearest) {
			lands = true;
			nearest = away;
			landing = each;
		}
	}
	if (lands && here >= 0 && landing.IsSamePlace(landings[here]))
		lands = false;
}

void MarkerListhook::DrawLanding(unsigned int width) {
	const int index = IndexOf(pressed);
	if (!lands || index < 0)
		return;
	if (landing.parent >= 0 && !IsOpen((unsigned int)landing.parent)) {
		Framehook::DrawEdge(GetX(), PlaceTop((unsigned int)PlaceOf(landing.parent)), width,
			MM_ROW_HEIGHT, Tokens::Fill::Accent);
		return;
	}
	const unsigned int place = (unsigned int)(std::lower_bound(shown.begin(), shown.end(),
		landing.before) - shown.begin());
	const unsigned int left = RowLeft(rows[index]);
	const unsigned int y = PlaceTop(place);
	RowCarry::DrawLanding(GetX() + left, (std::max)(y, GetY() + 1), width > left ? width - left : 0);
}

// To the end of the row's name, or of what a folded group says it hides.
unsigned int MarkerListhook::CopyWidth(unsigned int place) {
	const Fit& fit = Fitted(place);
	const unsigned int end = fit.count.empty() ?
		RowLeft(rows[shown[place]]) + LabelLeft() +
			(unsigned int)Texthook::GetTextSize(fit.name, Tokens::Type::Body).x :
		fit.countX + (unsigned int)Texthook::GetTextSize(fit.count, Tokens::Type::Body).x;
	return (std::min)(RowWidth(), end + ML_LIST_PAD);
}

void MarkerListhook::DrawOverlay() {
	Lock();
	const int place = carrying ? PlaceOf(IndexOf(pressed)) : -1;
	if (place >= 0) {
		RowCarry::Copy::Place at = RowCarry::InHand(grabX, grabY, CopyWidth((unsigned int)place));
		if (overList) {
			at.x = (int)GetX();
			at.width = RowWidth();
		}
		at = copy.Toward(overList ? this : NULL, at);
		RowCarry::DrawCopy(at, MM_ROW_HEIGHT);
		DrawLanding(RowWidth());
		DrawContent((unsigned int)place, at.x, at.y, InHand, false, OnRow);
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
		staying = -1;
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

void MarkerListhook::SetShowing(Showing next) {
	Lock();
	if (next != showing) {
		showing = next;
		staying = -1;
		first = 0;
		Reshow();
		reveal = true;
	}
	Unlock();
}

void MarkerListhook::KeepShown(int id) {
	Lock();
	if (Narrowed()) {
		staying = id;
		Reshow();
	}
	Unlock();
}

unsigned int MarkerListhook::GetFoundCount() {
	Lock();
	const unsigned int count = foundCount;
	Unlock();
	return count;
}

int MarkerListhook::GetNeighbour(int id) {
	Lock();
	const int index = IndexOf(id);
	const int to = index < 0 ? -1 : ListTree::Neighbour(nodes, shown, (unsigned int)index);
	const int found = to < 0 ? -1 : rows[to].id;
	Unlock();
	return found;
}

bool MarkerListhook::IsRenaming() {
	Lock();
	const bool is = renaming >= 0;
	Unlock();
	return is;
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
	if (!IsActive() || (!up && InRenameBox(x, y)))
		return false;

	Lock();
	// The release of a press that became a carry is the drop, or nothing where
	// Escape has already put the row back.
	if (up && carried) {
		carried = false;
		const int index = IndexOf(pressed);
		if (carrying && lands && index >= 0)
			Move((unsigned int)index, landing);
		EndCarry();
		Unlock();
		return true;
	}
	if (up)
		pressed = -1;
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
	// fold is made, on the row that was pressed. A box or a cross is clicked only
	// where it was pressed too.
	const unsigned int index = shown[place];
	const MarkerListRow& row = rows[index];
	const Part part = PartAt(index, x);
	if (!up) {
		EndCarry();
		carried = false;
		pressedPart = part;
		pressedOn = row.id;
		pressed = part == OnHandle ? row.id : -1;
		const unsigned int now = GetTickCount();
		doubled = row.nameable && part == OnRow && row.id == clickedOn &&
			now - clickedAt <= GetDoubleClickTime() &&
			std::abs((int)x - pressX) <= ML_DOUBLE_REACH && std::abs((int)y - pressY) <= ML_DOUBLE_REACH;
		// The third press of three is a click of its own.
		clickedOn = part == OnRow && !doubled ? row.id : -1;
		clickedAt = now;
		pressX = (int)x;
		pressY = (int)y;
	} else if (row.id != pressedOn) {
		// Let go of over another row, which was not clicked.
	} else if (pressedPart == OnBox || pressedPart == OnCross) {
		if (part == pressedPart)
			(part == OnBox ? toSwitch : toRemove) = row.id;
	} else if (part == OnMarker) {
		Fold(index, IsOpen(index));
	} else if (!row.caption) {
		selected = row.id;
		if (doubled)
			toRename = row.id;
	}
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
		bool hovered, Part over) {
	unsigned int index = shown[place];
	const MarkerListRow& row = rows[index];
	if (row.caption) {
		Texthook::Draw(GetX() + RowLeft(row), y + MM_CAPTION_TEXT_TOP, None, Tokens::Type::Body,
			ML_CAPTION_COLOR, "%s", Fitted(place).name.c_str());
		return;
	}

	// What is under a group being carried goes with it.
	const int held = carrying ? IndexOf(pressed) : -1;
	if (held >= 0 && index >= (unsigned int)held && index < ListTree::End(nodes, (unsigned int)held)) {
		RowCarry::DrawPlaceholder(GetX(), y, width, MM_ROW_HEIGHT);
		DrawContent(place, GetX(), y, LeftBehind, false, OnRow);
		return;
	}
	const bool chosen = row.id == selected;
	if (chosen)
		Boxhook::Draw(GetX(), y, width, MM_ROW_HEIGHT, ML_ROW_BAND, BTNormal);
	if (chosen && row.removable && !carrying)
		RowAction::Draw(Icons::Close, GetX() + width, y, MM_ROW_HEIGHT, hovered && over == OnCross);
	DrawContent(place, GetX(), y, chosen ? Chosen : AtRest, hovered, over);
}

void MarkerListhook::DrawContent(unsigned int place, unsigned int x, unsigned int y, Look look,
		bool hovered, Part over) {
	unsigned int index = shown[place];
	const MarkerListRow& row = rows[index];
	unsigned int left = x + RowLeft(row);
	const bool picked = look == Chosen || look == InHand;
	const bool held = look == InHand || (row.id == pressed && look != LeftBehind);
	if (row.movable && !Narrowed() && (held || hovered))
		RowCarry::DrawHandle(x, y, MM_ROW_HEIGHT,
			held || over == OnHandle ? Tokens::Fill::Lit : Tokens::Fill::Mark);

	if (row.boxed)
		Checkhook::DrawBox(x + BoxLeft(), y + (MM_ROW_HEIGHT - CHECK_BOX_SIZE) / 2,
			row.state == MarkerListRow::On, look != LeftBehind && (!row.muted || picked),
			hovered && over == OnBox);

	int iconX = (int)left + ML_ROW_ICON_CENTRE;
	int centreY = (int)y + MM_ROW_HEIGHT / 2;
	if (row.group) {
		// Centred where a marker's icon is, on the row's middle pixel.
		DrawGroupMarker(iconX - UI_GROUP_MARKER_SIZE / 2, centreY - UI_GROUP_MARKER_SIZE / 2,
			UI_GROUP_MARKER_SIZE, !IsOpen(index),
			hovered && over == OnMarker ? Tokens::Fill::Lit : Tokens::Fill::Mark);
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
	if (look == LeftBehind)
		color = ML_ROW_OFF;
	else if (picked)
		color = ML_ROW_SELECTED;
	else if (hovered && over != OnBox)
		color = row.group ? ML_GROUP_HOVER : ML_ROW_HOVER;
	else if (row.state == MarkerListRow::Off || row.muted)
		color = ML_ROW_OFF;
	else if (!row.plain && !row.style.Draws() && row.state == MarkerListRow::Unstated)
		color = ML_ROW_OFF;
	if (row.id == renaming)
		return;
	const Fit& fit = Fitted(place);
	Texthook::Draw(left + LabelLeft(), y + ML_ROW_TEXT_TOP, None, Tokens::Type::Body,
		color, "%s", fit.name.c_str());
	if (!fit.count.empty())
		Texthook::Draw(x + fit.countX, y + ML_ROW_TEXT_TOP, None, Tokens::Type::Body,
			ML_COUNT_COLOR, "%s", fit.count.c_str());
}

void MarkerListhook::OnDraw() {
	if (!IsActive()) {
		dragging = false;
		EndCarry();
		EndRename();
		return;
	}
	Lock();
	FollowCarry();
	if (staying >= 0 && staying != selected) {
		staying = -1;
		Reshow();
	}
	if (reveal)
		Reveal();
	FollowRename();
	// There is no mouse move event to hang a drag off, so the thumb catches up
	// with the cursor here, once per frame.
	if (dragging && Scrolls()) {
		unsigned int travel = ySize > ThumbHeight() ? ySize - ThumbHeight() : 0;
		int top = (int)Hook::GetMouseY() - grabOffset - (int)GetY();
		first = Scrollbar::ScrollForThumbTop(top, travel, MaxFirst());
	}

	unsigned int width = RowWidth();
	if (fittedWidth != width) {
		fittedWidth = width;
		fits.assign(shown.size(), Fit());
	}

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
	int hovered = carrying || IsCoveredAt(mouseX, mouseY) ? -1 : PlaceAt(mouseX, mouseY);
	unsigned int y = GetY(), count = VisibleCount();
	for (unsigned int place = first; place < first + count; place++) {
		const bool over = (int)place == hovered;
		DrawRow(place, y, width, over, over ? PartAt(shown[place], mouseX) : OnRow);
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
