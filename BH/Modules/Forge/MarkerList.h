#pragma once
#include <set>
#include <string>
#include <vector>
#include "../../Drawing/Hook.h"
#include "../../Drawing/ListDrag.h"
#include "../../Drawing/ListTree.h"
#include "../../Drawing/Overlay.h"
#include "../../Drawing/RowCarry.h"
#include "../../Drawing/Atoms/Texthook/TextMetrics.h"
#include "../../Drawing/MapIcon/MapIconStyle.h"
#include "../../Drawing/Molecules/Inputhook/Inputhook.h"

// Above a tab's first row and below whatever is lowest in it, clear of the
// footer's rule.
#define MM_TOP				::Drawing::Tokens::Space::M
#define MM_BOTTOM			::Drawing::Tokens::Space::M
#define MM_TEXT_HEIGHT		::Drawing::BodyTextHeight

// Tall enough for the game's sprite with room above and below it, so a marker
// drawn as it stays clear of the rows on either side. The name is centred on it.
#define MM_ROW_HEIGHT		::Drawing::Tokens::Size::RowIcon

// A caption over the rows that follow it, which only names them: shorter than a
// row, with its text low in it so it sits with what it names.
#define MM_CAPTION_HEIGHT	20
#define MM_CAPTION_TEXT_TOP	7

// One row of the marker list.
struct MarkerListRow {
	// A caption is not a marker: it cannot be picked, and has no id.
	bool caption;

	// A group is a heading over the rows after it that are deeper than it. It is
	// picked as a marker is, and folds away what is under it.
	bool group;

	// How many groups the row is under.
	unsigned int depth;

	// The panel's own number for the marker, which is what the list says is
	// picked. It outlives the rows being given again.
	int id;

	// A row for something that is not a marker: it is picked as a marker is,
	// with nothing drawn ahead of its name.
	bool plain;

	// Whether what the row stands for is switched on or off, for a row of
	// something that is. The name of one that is off is dimmed, and so is one
	// where what it belongs to is off, whatever it is set to itself.
	enum State { Unstated, On, Off };
	State state;
	bool muted;

	// The name of a marker that draws nothing is dimmed as well, but not where the row
	// stands for an item, which can be seen on the ground with no marker on the map.
	bool item;

	// Whether what it stands for is locked, by itself or with what it belongs to. The
	// first has a lock where a handle would be, and the second while it is pointed at.
	bool locked;
	bool underLocked;

	// The order of what it stands for is the user's, so it can be carried to
	// another place among the ones beside it, or into another group, by the handle
	// that is ahead of it while it is pointed at.
	bool movable;

	// It can be taken out, by the cross at its end while it is the one picked.
	bool removable;

	// What it stands for has a name that is the user's to give, written over the
	// row on a double click. A row with none goes by what it is, so the name is not
	// always what the row says.
	bool nameable;
	std::string name;

	std::string label;
	std::string help;		// shown over the row while it is pointed at
	MapIconStyle style;		// the marker, as the row draws it ahead of its name

	MarkerListRow() : caption(false), group(false), depth(0), id(-1), plain(false),
		state(Unstated), muted(false), item(false), locked(false), underLocked(false), movable(false),
		removable(false), nameable(false) {};

	// The same row, saying how it is set.
	MarkerListRow Switched(bool on, bool underSomethingOff = false) const {
		MarkerListRow row = *this;
		row.state = on ? On : Off;
		row.muted = underSomethingOff;
		return row;
	};

	// The same row, for an item that is hidden or is not.
	MarkerListRow Item(bool hidden) const {
		MarkerListRow row = *this;
		row.item = true;
		row.muted = hidden;
		return row;
	};

	// Whether it is on, and so is what it belongs to.
	bool InUse() const { return state == On && !muted; };

	// The same row, saying whether it is locked.
	MarkerListRow Locked(bool itself, bool underSomethingLocked = false) const {
		MarkerListRow row = *this;
		row.locked = itself;
		row.underLocked = underSomethingLocked;
		return row;
	};

	// Whether it is to stay as it is and where it is.
	bool IsLocked() const { return locked || underLocked; };

	// The same row, under so many groups.
	MarkerListRow Under(unsigned int groups) const {
		MarkerListRow row = *this;
		row.depth = groups;
		return row;
	};

	// The same row, able to be carried.
	MarkerListRow Movable() const {
		MarkerListRow row = *this;
		row.movable = true;
		return row;
	};

	// The same row, able to be taken out.
	MarkerListRow Removable() const {
		MarkerListRow row = *this;
		row.removable = true;
		return row;
	};

	// The same row, able to be renamed from what it is called now.
	MarkerListRow Named(const std::string& called) const {
		MarkerListRow row = *this;
		row.nameable = true;
		row.name = called;
		return row;
	};

	static MarkerListRow Caption(const std::string& label, const std::string& help = "") {
		MarkerListRow row;
		row.caption = true;
		row.label = label;
		row.help = help;
		return row;
	};

	static MarkerListRow Marker(int id, const std::string& label, const MapIconStyle& style,
			const std::string& help = "") {
		MarkerListRow row;
		row.id = id;
		row.label = label;
		row.style = style;
		row.help = help;
		return row;
	};

	static MarkerListRow Plain(int id, const std::string& label, const std::string& help = "") {
		MarkerListRow row;
		row.id = id;
		row.plain = true;
		row.label = label;
		row.help = help;
		return row;
	};

	static MarkerListRow Group(int id, const std::string& label, const std::string& help = "") {
		MarkerListRow row = Plain(id, label, help);
		row.group = true;
		return row;
	};

	bool operator==(const MarkerListRow& other) const {
		return caption == other.caption && group == other.group && depth == other.depth &&
			id == other.id && plain == other.plain && state == other.state &&
			muted == other.muted && item == other.item && locked == other.locked &&
			underLocked == other.underLocked &&
			movable == other.movable && removable == other.removable &&
			nameable == other.nameable && name == other.name &&
			label == other.label && help == other.help && style == other.style;
	};
};

// A row that was carried to another place, for whoever owns the rows to move.
struct MarkerListMove {
	int id;					// of the row, and of the group it was put in,
	int parent;				// -1 for none
	unsigned int at;		// where in the group, counted with the row already there

	// The same in the rows as given: which row it is, and the one it was put
	// straight above, one past the last for the end.
	unsigned int row, before;
};

// The list down the left of a Forge tab: each marker as it is drawn and its name,
// under captions where the tab has more than one kind of them. A click makes a
// marker the one being edited, and the one being edited stands on a band.
//
// Rows can nest under groups, which fold: a group's marker is clicked, or the
// left and right arrows are pressed, to fold and open it. Everything under an
// open group is stepped in and has the group's guide beside it, as GroupStyle
// draws one. A fold is remembered by the group's id, so it outlives the rows
// being given again.
//
// A search leaves the rows whose names hold it, with the groups they are in and
// whatever is under a group whose name holds it. While there is one every group
// is open, and the folds come back once it is cleared. The list can also be
// narrowed to the rows that are on, or to those that are not, with the groups
// they are in, which fold as they do otherwise. One the owner says to keep stays
// among them until another is picked or the list is narrowed some other way, so a
// row does not go from under whoever switches it.
//
// A row that can be moved has a handle ahead of it while the mouse is on the row.
// One dragged by its handle is carried: the row stays in its place, dimmed, and a
// copy the list is seen through follows the mouse. A line is drawn where it would land, at the
// depth it would have there, or a group that is folded is edged where it would go
// into that. What is under a group goes with it. The rows stay where they are
// until whoever owns them has moved it and given them again. A list that is
// searched or narrowed does not show all a row would be carried among, so none can
// be.
//
// A row's cross, and the keys that switch the row picked or take it out, are asked
// after in the same way: the list changes nothing itself, and says which row was to
// be switched or taken out.
//
// A row that is locked has no handle, no cross and no box to rename it in, and nothing
// under it can be carried up past it, or into it where it is a group. A group with a
// locked row in it stays where it is as well, but can be renamed. The keys are still
// asked after for either, so that the owner can say why nothing came of them.
//
// A double click on the name of a row that can be renamed puts a box over it, with
// the name in it selected. Enter or a click anywhere else keeps what is typed, for
// whoever owns the rows to take, and Escape leaves the name as it was. A right
// click picks the row it is on and is handed over with where it was, where the
// owner has a menu for its rows.
//
// The rows are given whole, as often as every frame, and only measured again
// when they differ. A list with more rows than room scrolls by whole rows, with
// the bar every scrolling thing here draws.
class MarkerListhook : public Drawing::Hook, public Drawing::Overlay {
	public:
		// Which rows the list is narrowed to, by whether each is in use.
		enum Showing { ShowAll, ShowInUse, ShowNotInUse };

	private:
		std::vector<MarkerListRow> rows;
		std::vector<Drawing::ListTree::Node> nodes;	// parallel to rows

		// Which rows are drawn, as ascending indices into rows. Places in it
		// are what the view and the hit tests count in.
		std::vector<unsigned int> shown;

		// How a row's name is drawn: cut to the width the list was last drawn at,
		// with what a folded group says it hides, and where that is said.
		struct Fit {
			bool made;
			std::string name, count;
			unsigned int countX;

			Fit() : made(false), countX(0) {};
		};

		// Parallel to shown. Measuring thousands of names takes longer than a frame
		// has, so each is fitted only once its row is drawn.
		std::vector<Fit> fits;
		unsigned int fittedWidth;

		std::set<int> folded;		// groups' ids
		std::string needle;			// what is searched for, as ListTree matches it
		std::string emptyText;		// said where a search leaves no row
		Showing showing;
		int staying;				// the id of a row kept whatever the list is narrowed to, or -1
		std::vector<bool> kept;		// parallel to rows while the list is narrowed, or empty
		unsigned int foundCount;

		unsigned int xSize, ySize;
		unsigned int first;			// the place in shown drawn at the top
		int selected;				// the id picked, or -1
		bool reveal;				// bring the picked row into view when next drawn
		bool dragging;
		int grabOffset;

		bool handles;				// some row can be moved
		bool marks;					// something stands ahead of some row's name
		int pressed;				// the id of the row held by the mouse, or -1
		int pressX, pressY;
		bool carrying;				// it has moved since, and is carried
		bool carried;				// the press became a carry, so its release is no click
		int grabX, grabY;			// from the copy's corner to the mouse
		Drawing::RowCarry::Copy copy;
		bool overList;
		unsigned long long scrolledAt;
		bool lands;					// it is over somewhere it could be put
		Drawing::ListDrag::Landing landing;
		bool hasMoved;				// a move nobody has taken yet
		MarkerListMove moved;

		// What of a row is under the mouse, and what the press now held was on.
		enum Part { OnRow, OnHandle, OnMarker, OnCross };
		Part pressedPart;
		int pressedOn;				// the id of its row, or -1
		int toSwitch, toRemove;		// the id of the row asked for and not yet taken, or -1

		Drawing::Inputhook* renameBox;
		int renaming;				// the id of the row the box is over, or -1
		bool renameDropped;			// Escape was pressed in it
		int toRename;				// the id of the row to be renamed and not yet put in the box, or -1
		int renamed;				// the id of a row with a new name nobody has taken yet, or -1
		std::string renamedTo;
		int clickedOn;				// the id of the row last clicked by its name, or -1,
		unsigned int clickedAt;		// and when
		bool doubled;				// the press now held is the second of a double click

		bool menus;					// the owner has a menu for its rows
		int menuPressed;			// the id of the row the right button went down on, or -1
		int menuFor;				// the id of a row whose menu nobody has taken yet, or -1
		unsigned int menuX, menuY;

		static unsigned int RowHeight(const MarkerListRow& row);

		// All of these assume the lock is held.
		bool Searching() const { return !needle.empty(); };
		bool Narrowed() const { return Searching() || showing != ShowAll; };
		// Whether a row is locked, or anything under it is.
		bool HoldsLocked(unsigned int index) const;
		void Reshow();
		const Fit& Fitted(unsigned int place);
		unsigned int MaxFirst() const;
		unsigned int VisibleCount() const;
		bool Scrolls() const { return MaxFirst() > 0; };
		unsigned int RowWidth() const;
		unsigned int RowLeft(const MarkerListRow& row) const;
		unsigned int LabelLeft() const;
		unsigned int TakenBeside(const MarkerListRow& row) const;
		int IndexOf(int id) const;
		int PlaceOf(int index) const;
		int PlaceAt(unsigned int x, unsigned int y);
		Part PartAt(unsigned int index, unsigned int x);
		bool IsOpen(unsigned int index) const;
		void Fold(unsigned int index, bool fold);
		unsigned int PlaceTop(unsigned int place);
		void Reveal();
		unsigned int ThumbHeight();
		unsigned int ThumbTop();
		bool InBar(unsigned int x, unsigned int y);
		std::vector<Drawing::ListDrag::Landing> LandingsOf(unsigned int index) const;
		void Move(unsigned int index, const Drawing::ListDrag::Landing& to);
		void StartCarry();
		void EndCarry();
		void FollowCarry();
		void Land(unsigned int index, int middle);
		void DrawLanding(unsigned int width);
		unsigned int CopyWidth(unsigned int place);
		void FollowRename();
		void EndRename();
		bool InRenameBox(unsigned int x, unsigned int y);
		void DrawGuides(unsigned int place, unsigned int y, int lit);
		void DrawRow(unsigned int place, unsigned int y, unsigned int width, bool hovered, Part over);

		// What is on a row that is no caption, from its handle to its name, with x
		// and y its corner.
		enum Look { AtRest, Chosen, LeftBehind, InHand };
		void DrawContent(unsigned int place, unsigned int x, unsigned int y, Look look,
			bool hovered, Part over);

	public:
		MarkerListhook(Drawing::HookGroup* group, unsigned int x, unsigned int y);

		void SetRows(const std::vector<MarkerListRow>& newRows);

		// Gives one row again, the one with its id, without the others being looked
		// at. Only what it says and how it is drawn can differ, not what it is under
		// or what it can have done to it.
		void SetRow(const MarkerListRow& row);

		unsigned int GetXSize() { return xSize; };
		unsigned int GetYSize() { return ySize; };
		void SetSize(unsigned int width, unsigned int height);
		void Resize(unsigned int width, unsigned int height) { SetSize(width, height); };

		// As wide as the room it is given, its names cut to fit, and as tall as
		// every row together. The layout asks several times a frame, and measuring
		// the names of thousands of rows for it takes longer than the frame has.
		unsigned int GetNaturalXSize() { return 0; };
		unsigned int GetNaturalYSize();

		// The marker picked, by id, -1 for none. Picking one brings it into view,
		// opening the groups it is under, whether its row has been given yet or
		// is given next.
		int GetSelected();
		void SetSelected(int id);

		// Moves the pick by whole rows shown, past the captions, stopping at the
		// ends. With nothing picked it starts from the first.
		void MoveSelection(int delta);
		void SelectFirst();
		void SelectLast();

		// What the left and right arrows do on the row picked: left folds an open
		// group or goes up to the group a row is in, right opens a folded group
		// or goes down to the first row in an open one.
		void StepOut();
		void StepIn();

		// Moves the row picked to the next place up or down that it can have,
		// into the next group past the end of its own.
		void MovePicked(int step);

		// The last row moved, once. Whoever owns the rows asks as it next draws,
		// moves what the row stands for and gives the rows again.
		bool TakeMove(MarkerListMove& move);

		// What the space bar and Delete do to the row picked: switch it, and the same
		// as a click on its cross. False for a row that is neither on nor off, and for
		// one with no cross.
		bool SwitchPicked();
		bool RemovePicked();

		// The last row to be switched, and the last to be taken out, once.
		bool TakeSwitch(int& id);
		bool TakeRemove(int& id);

		// Puts the box over a row's name, as a double click on it does. The last row
		// given another name, once, and the name as typed, which may be nothing.
		// Renaming is given up, and what was typed with it, where the rows turn out
		// not to be the ones there were.
		void Rename(int id);
		bool TakeRename(int& id, std::string& name);
		void CancelRename();
		bool IsRenaming();

		// Whether a right click asks for a menu, and the last row one was asked
		// for, once, with where to open it.
		void SetHasMenus(bool has);
		bool TakeMenu(int& id, unsigned int& x, unsigned int& y);

		// Whether the group with the id is folded, and folding it, which leaves
		// the pick where it is, for a caller moving folds about as its groups
		// move. A group not given yet is folded as soon as it is. A fold made
		// with the mouse or the keys moves the pick from a row it hides up to
		// the group.
		bool IsFolded(int id);
		void SetFolded(int id, bool fold);

		// What the rows are searched for, as typed, and what the list says where
		// the search leaves nothing.
		void SetSearch(const std::string& typed);
		void SetEmptyText(const std::string& text);

		void SetShowing(Showing next);
		void KeepShown(int id);

		// How many rows other than groups and captions the search and the narrowing
		// leave, those in a folded group among them.
		unsigned int GetFoundCount();

		// The row to pick once the one with the id is taken out, or -1 for none:
		// ListTree::Neighbour of the rows shown.
		int GetNeighbour(int id);

		// The row under the mouse, as an index into the rows as given, captions
		// included; -1 for none. And where a row is on screen, false for one that
		// is scrolled out of view or not shown.
		int GetHoveredRow();
		bool GetRowBox(unsigned int index, unsigned int& x, unsigned int& y,
			unsigned int& width, unsigned int& height);
		const MarkerListRow* GetRow(unsigned int index);

		bool OnLeftClick(bool up, unsigned int x, unsigned int y);
		bool OnRightClick(bool up, unsigned int x, unsigned int y);
		bool OnKey(bool up, BYTE key, LPARAM lParam);
		bool OnMouseWheel(int notches, unsigned int x, unsigned int y);
		void OnDraw();

		Drawing::Hook* OverlayHook() { return this; };
		bool OverlayContains(unsigned int x, unsigned int y) { return InRange(x, y); };
		void DrawOverlay();
		void DismissOverlay();
};
