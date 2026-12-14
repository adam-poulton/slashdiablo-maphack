#pragma once
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "../Window/UIPanel.h"
#include "SettingsRegistry.h"
#include "SettingsSearch.h"

class HudSamplehook;
class SettingsPanel;

// The bar across a row that opens and shuts what is under it, a heading or a
// HUD's appearance, and the whole of what a click on that row lands on. The
// full width of the row, so the target is one predictable line rather than
// however wide the label happened to be. It draws nothing.
class SettingsRowBar : public Drawing::Boxhook {
	private:
		SettingsPanel* panel;
		unsigned int row;
	public:
		SettingsRowBar(Drawing::HookGroup* group, SettingsPanel* panel,
			unsigned int row);

		void OnDraw() {};
		bool OnLeftClick(bool up, unsigned int x, unsigned int y);
};

// The settings window's one panel, laid out from the registry: the pages down
// the left, and beside them the page in hand, a section after another.
//
// The only place a setting is positioned or sized. A module says what its
// settings are; how they are drawn is decided here, once, for all of them - label
// and control on a line, the control against the right edge of its column so it
// tracks the window, a setting that depends on another indented under it and
// greyed out while it is off, help on hover, and what happens when the window is
// resized or the settings are filtered.
//
// A window wide enough for two columns lays the page's sections in two, read
// down the first and then the second, so a control is never far from its name.
// A section is whole in its column. Where the second column starts is settled
// with every section open, so folding one never moves another across.
//
// A section whose first setting switches the rest of it on and off is switched
// from its heading, by a tick before the title, and that setting has no row of
// its own.
//
// A window too narrow for the rail beside a page lists the pages in a dropdown
// above it.
//
// The last page is every binding again, under the name of the page each is set
// on: a second row for the same setting, which sets the same key. A key that
// two settings are bound to is marked on every row that shows it.
//
// How a HUD is written is one row, which shows the style as the HUD draws it
// and opens the settings that make it up under itself. They start put away,
// and a search finds them as it finds any setting. A link is a row whose
// button opens the window the rest of a feature is set in.
//
// A row is a container: what is on it says how it shares the row's width and
// the container puts each thing there, every hook's text on one line. The panel
// only says how far in a row starts, how tall it is and which rows are shown.
//
// Rows are built once and laid out again as needed. Filtering and resizing both
// only lay out again, so neither destroys a control the user might be part way
// through using.
//
// Every setting is under the heading of its section, which folds the section
// away and starts open: a page is short enough to be read whole, and a fold is
// the player's to make, and is kept in UI.ini with the window's place.
//
// The panel holds a row for every setting in the window rather than only for
// the page in hand, and shows that page until a search widens it to all of
// them. That is what makes a search cross the pages: somebody searching does
// not know which page the setting is on - that being the reason to search
// rather than browse - and a result therefore has to be able to come from
// anywhere and to say where it came from.
class SettingsPanel : public UIPanel {
	private:
		// One row, as built. Which hooks exist depends on the kind: a checkbox
		// draws its own label, so those rows have no separate label, and a note is
		// nothing but lines of text.
		struct Row {
			// What the row stands for, or NULL for a section's heading, which
			// the layout names and nothing registers.
			const Settings::Descriptor* setting;

			// On a heading, the setting that switches its section on and off,
			// which the heading carries the switch and the binding of.
			const Settings::Descriptor* master;

			// On the Hotkeys page, the row the setting has on its own page, by
			// its place in rows. -1 on every other row.
			int mirrorOf;

			// The container everything on the row is built into, which is what
			// the scrolling box is given: a row across, or for a note its lines
			// one under another.
			Drawing::Flexhook* line;
			Drawing::Texthook* label;	// NULL where the control labels itself
			Drawing::Hook* control;		// what you change, or NULL

			// The switch on a setting that has both a switch and a value, drawn as
			// the checkbox that names the row. It names rather than sits beside the
			// value so that it lands in the same column as the checkbox on every
			// plain on/off row, and the column reads down the panel.
			Drawing::Checkhook* nameSwitch;
			Drawing::Keyhook* hotkey;	// the binding beside it, or NULL

			// A heading's own three parts: what takes the click, the fold marker,
			// and how many settings are hidden. A HUD's appearance has the first
			// two, and they are NULL on every other row.
			SettingsRowBar* bar;
			Drawing::Iconhook* marker;
			Drawing::Texthook* count;

			// On a HUD's appearance, the style as the HUD draws it, which is also
			// the row's control. On a setting that is part of one, the row of the
			// appearance it is under, by its place in rows, and -1 on any other.
			HudSamplehook* sample;
			int under;

			// A note is wrapped to the width of the window, and a Texthook is one
			// line, so a note is drawn as several of them.
			std::vector<Drawing::Texthook*> noteLines;

			// Where the row is. Held on the row rather than read off the
			// descriptor because a heading has no descriptor to read it off.
			std::string page;
			Settings::Section section;	// Count on the Hotkeys page

			// The fold the row is under, or is the heading of, by the name it is
			// remembered under. What a heading says is its title.
			std::string fold;
			std::string title;

			bool heading;

			unsigned int indent;
			unsigned int height;		// as laid out; a note grows with its text

			// The rows of the box it lies across, from the first. One, except
			// beside a column whose rows are cut elsewhere.
			unsigned int boxRow, boxRows;
			bool enabled;				// its parent is on, or it has no parent

			// On a set, the line of text and the options its box was last brought
			// in step with, which say whether the setting or the box has changed
			// since.
			std::string setText;
			std::vector<unsigned int> setChosen;
			bool setShown;

			// What a search finds the row by: its label and config key, a
			// heading's being those of the setting it switches by, its page and
			// section, and its help. Empty on a row a search passes over.
			Settings::Search::Fields found;

			// The heading of the section this row is in, which is never -1 on a
			// row that is not itself a heading. It is what hides the row, whatever
			// the setting it depends on is doing.
			int headingRow;

			Row() : setting(NULL), master(NULL), mirrorOf(-1), line(NULL), label(NULL), control(NULL),
				hotkey(NULL), nameSwitch(NULL), bar(NULL), marker(NULL), count(NULL),
				sample(NULL), under(-1), section(Settings::Section::Count), heading(false), indent(0),
				height(0), boxRow(0), boxRows(1), enabled(true), setShown(false), headingRow(-1) {};
		};

		// The pages that have a setting on them, in the order they are listed in,
		// which is the order a search puts its results in. A page nothing has
		// registered on is not listed.
		std::vector<Settings::Layout::Page> pages;
		std::string page;			// the one in hand

		// The whole panel: the rail and the rule after it, or the dropdown that
		// stands in for them, and the box the page scrolls in.
		Drawing::Flexhook* root;

		// The pages, under the captions of their groups. Its selection is the
		// page in hand, and nothing while a search is showing every page's.
		Drawing::Flexhook* side;	// the rail and what stands between it and the page
		Drawing::Flexhook* railPane;
		Drawing::Listhook* rail;
		std::vector<int> railPages;	// each row's place in pages, -1 for a caption
		unsigned int railWidth;

		// The pages again as a dropdown, shown in place of the rail where the
		// window has no room for it.
		Drawing::Flexhook* top;
		Drawing::Combohook* chooser;
		unsigned int chosen;		// the page the dropdown says, by its place in pages
		bool narrow;

		Drawing::Scrollhook* box;
		std::vector<Row> rows;
		std::map<std::string, unsigned int> byKey;	// so a row can find its parent
		std::vector<unsigned int> shown;			// indices into rows, filtered

		// Sits outside the panel and over the top of it, which is why it is a bare
		// Tooltiphook rather than one of the panel's hooks: a hook inside the
		// scrolling box would be clipped to it and drawn under its neighbours.
		Drawing::Tooltiphook* helpTip;
		int shownHelp;				// row the tip was built for, or -1

		// Whether the tip is for the row the keyboard is on rather than the one
		// under the mouse, which is whichever of them moved last, and the row
		// and the cursor as they were last seen, to tell.
		bool helpByKey;
		int helpFocusRow;
		unsigned int helpMouseX, helpMouseY;

		std::string query;			// active filter, always lowercase
		std::vector<std::string> words;	// the query's, every one of which a row must match
		int focusRow;				// index into rows, or -1

		// Folds, by name rather than by row, so they outlive the rows they
		// were made against: any module registering a setting rebuilds every row
		// in the panel, and a fold held on a row would be lost with it.
		std::set<std::string> folded;
		std::string foldsUnder;		// the section of UI.ini they are kept in

		// The appearances that are open, by key for the reason folds are by name.
		// Not kept: one is opened to be used, and is shut when the window next
		// opens.
		std::set<std::string> opened;

		// Row to bring into view after the next layout, or -1. A fold is laid out
		// again from the top, so without this the heading that was clicked would
		// walk off the screen as the rows under it appeared.
		int scrollToRow;

		std::function<void()> onEndSearch;

		unsigned int builtVersion;	// registry version the rows were built for
		unsigned int laidOutWidth, laidOutHeight;
		bool needsLayout;

		// Builds a control per setting, once. Measures text, so it belongs on the
		// draw thread.
		void Build();

		// One section's rows, its heading first, appended to whatever is
		// already there. A section nothing has registered in has none.
		void BuildSection(Drawing::HookGroup* content, const std::string& page,
			Settings::Section section);

		void AddHeadingRow(Drawing::HookGroup* content, const std::string& page,
			Settings::Section section, const std::string& title, const std::string& fold,
			const Settings::Descriptor* master);

		// The Hotkeys page's rows: a heading for each page that binds a key and
		// under it a row for each binding, appended to the rows of the pages.
		void BuildHotkeys(Drawing::HookGroup* content);

		// Makes every dropdown, and every text box with them, one width: as wide
		// as the longest value any of them shows, within a limit.
		void FitDropdowns();

		// The rows on their own pages that bind a key, by their places in rows,
		// the keys they were last seen bound to, and for each that shares its
		// key the others it shares with.
		std::vector<unsigned int> bound;
		std::vector<unsigned int> boundKeys;
		std::map<unsigned int, std::vector<unsigned int>> shared;

		// Marks the bindings that share a key, where the keys have changed.
		void MarkSharedKeys();

		// What a row's help says of the others on its key, or nothing.
		std::string SharedText(unsigned int row);

		// The rail's rows, and how wide it has to be to say them.
		void BuildRail();

		// Turns to a page, from its top.
		void ShowPage(const std::string& name);
		int PageIndex(const std::string& name);
		int RailRow(const std::string& name);	// the page's row on the rail, or -1

		// Picks a page on the rail, by its place in pages. The page follows.
		void TurnTo(int index);

		// Follows the rail: a row picked there is the page to show, and ends a
		// search, which the window is asked to do since the box is its own.
		void FollowRail();

		// Whether the window has the room for the rail beside a page.
		bool RailFits();

		// A page picked from the dropdown is picked on the rail.
		void FollowChooser();

		// What a heading reads as, which is where the rows under it live: the
		// section alone on its own page, and the page as well while a search is
		// crossing them.
		std::string HeadingText(const Row& row);

		// Places the rows that pass the filter and hands them to the box. Also
		// switches off the ones that do not, since a hook nothing draws is still a
		// hook that would take a click where it used to be.
		void Relayout();

		// Sets a row up, by its place in rows, for the width it is laid in and for
		// the column bindings are drawn in, and works out how tall it is.
		void SizeRow(unsigned int at, unsigned int width, unsigned int hotkeyColumn);

		void ApplyFilter();

		// Folding. Suspended while a search is running - a query that hid its own
		// matches would be no use - and the folds are kept rather than cleared, so
		// clearing the search restores exactly what the user had open.
		bool FoldingActive() { return query.empty(); };
		bool IsFolded(const Row& row);
		bool IsHeadingFolded(const Row& row);
		void ToggleHeading(unsigned int row);

		// Whether a row opens and shuts what is under it, whether it is shut, and
		// whether a row is under an appearance that is.
		bool Opens(const Row& row);
		bool IsShut(const Row& row);
		bool IsPutAway(const Row& row);
		unsigned int SettingsUnder(int headingRow);
		void KeepFolds();

		// How wide the column bindings are drawn in has to be, or zero where
		// nothing the panel could show binds a key and the column is given back to
		// the settings.
		//
		// Measured over every row the panel could show rather than the ones it is
		// showing: a column that came and went as a search narrowed its results
		// would slide every control on screen sideways on each keystroke. With no
		// query that is the page in hand, so a page that binds nothing gets the
		// width back; with one it is every row in the panel, since a search crosses
		// the pages and its results have to line up with each other whichever page
		// they came from.
		unsigned int MeasureHotkeyColumn();

		// Greys out and makes inert every setting whose parent is off. Done every
		// frame, because a parent can be switched off at any moment - by this
		// panel, by a hotkey, or by a reload.
		void ApplyDependencies();
		void SetRowEnabled(Row& row, bool enabled);
		bool SettingIsOn(const Row& row);

		// The setting a row is for: its own, or the one a heading switches by.
		const Settings::Descriptor* About(const Row& row);

		// A setting is something someone came looking for; a heading is something
		// the keyboard has to be able to reach, since a folded section would
		// otherwise be out of its reach entirely, and so are an appearance, for
		// what it opens, and a link.
		bool IsSetting(const Row& row);
		bool IsFocusable(const Row& row);

		// Whatever carries the row's name: the label where there is one, the
		// control itself for the kinds that label themselves, and nothing at all
		// for a note.
		Drawing::Hook* NamedHook(const Row& row);

		// Draws every row's name in the colour that says what it is, and the band
		// behind the row the keyboard is on.
		//
		// Called every frame, since focus and the dependencies that grey a row out
		// both move without the rows being laid out again.
		void ApplyFocusColors();

		// Whether a row has anything for the tip to say.
		bool HasHelp(unsigned int row);
		void UpdateHelp();

		// Keeps a box and the value behind it in step. Here rather than in the
		// module that owns the value, so there is one of these rather than one per
		// setting.
		void SyncNumbers();
		void SyncText();
		void SyncSets();

		// Whether one of the panel's own boxes is being typed into, in which case
		// the keys that move the caret are the box's rather than the panel's.
		bool InputFocused();
		void ClearInputFocus();

		// Focus moves by position on screen; what it lands on is a setting.
		int FocusPosition();
		int FirstPositionInView();
		void SetFocusPosition(int position);
		void BringIntoView(const Row& row);
		void MoveFocus(int delta);
		void ActuateFocused(BYTE key);

	public:
		SettingsPanel(Drawing::UI* ui);
		~SettingsPanel();

		// Asked to empty the window's search box, which a page picked from the
		// rail does: the box is the window's, so the window is who is asked.
		void SetOnEndSearch(std::function<void()> handler) { onEndSearch = handler; };

		// Called by the bar across a row, which is the hook the click lands on:
		// folds a heading's section or opens it, and likewise what an appearance
		// is made up of.
		void ToggleRow(unsigned int row);

		std::string GetSearchPlaceholder();
		std::string GetStatus();
		unsigned int GetMinWidth();
		void Search(const std::string& text);
		void OnDraw();
		bool OnKey(bool up, BYTE key);
		void OnClose();
};
