#include "SettingsPanel.h"
#include <algorithm>
#include <stdlib.h>
#include <utility>
#include "../../BH.h"
#include "../../Common.h"
#include "../../D2Ptrs.h"
#include "../../Drawing/GroupStyle.h"
#include "../../Drawing/Layout/Columns.h"
#include "../../Drawing/Molecules/Combohook/MultiCombohook.h"
#include "../../Drawing/Overlay.h"
#include "../Tracking/HudSamplehook.h"
#include "SettingsBindings.h"
#include "SettingsSet.h"

using namespace Drawing;

// One line per setting. The controls are shorter than this and are centred in it,
// rather than each being nudged into place by hand the way the old tabs did it.
#define SETTINGS_ROW_HEIGHT		Tokens::Space::XL

// How far below the top of what is on a row its text is: where a box's is. Held
// on every row, so a row with nothing but a tick and its name puts the name at
// the height a row with a box beside it does, and the names of a page are evenly
// spaced whatever is beside them.
#define SETTINGS_TEXT_LINE		((int)TextInset(Tokens::Type::Body, Tokens::Size::Control))

// Above what is on a row: what leaves a box in the middle of the standard line,
// so boxes on rows one under another have twice this clear between them.
#define SETTINGS_ROW_LEAD		((SETTINGS_ROW_HEIGHT - Tokens::Size::Control) / 2)

// A heading gets a little more room, most of it above, so it reads as the start
// of something rather than as another row.
#define SETTINGS_HEADING_HEIGHT	(Tokens::Space::XL + Tokens::Space::XS)
#define SETTINGS_HEADING_LEAD	Tokens::Space::S

// Between the page and the section on a heading, while a search is crossing
// the pages. A result says where it lives by what is written above it, which is also
// where the room for it is: the right of a row belongs to the control.
#define SETTINGS_HEADING_SEPARATOR	" / "

// A heading is drawn the way GroupStyle draws one - a dim fold marker in a column
// of its own, the label after it, how many settings it is hiding while it is
// folded, and its rows indented in from its text - so a section reads as the
// headings in the info and accounts windows do.

// How far a setting that depends on another sits in from it, so one under a
// setting that is itself under another is in by twice this.
#define SETTINGS_INDENT			Tokens::Space::L

// A name with no box before it starts where a ticked row's does, past the room
// a box and its gap take, so the names of a section read down one column.
#define SETTINGS_NAME_INSET		(CHECK_BOX_SIZE + CHECK_LABEL_GAP)

// The arrow ahead of an appearance's name stands in the middle of the column a
// tick box would be in, and the style shown on the row is kept clear of the
// rows above and below it.
#define SETTINGS_OPENER_INSET	((CHECK_BOX_SIZE - UI_GROUP_MARKER_SIZE) / 2)
#define SETTINGS_SAMPLE_CLEAR	Tokens::Space::XXS

// A label beside a control is drawn as a checkbox draws its own: the reading
// order down the panel is the labels, and half of them being a different colour
// from the other half made two lists out of one.
#define SETTINGS_LABEL_COLOR	Tokens::Text::Action
#define SETTINGS_LABEL_HOVER	Tokens::Text::ActionHover

// The row the keyboard is on, which is its name drawn brighter than the rest and
// left that way until focus moves. A colour of its own rather than the hover
// colour: with one colour for both, a hovered row and the focused row read as the
// same thing, and hovering one row while another is focused reads as two focused
// rows. Where the mouse is resting on the focused row the focus colour is what is
// drawn, since the mouse is about to move on and the keyboard is not.
//
// A heading is the exception, being lit the same way whether it is focused or
// hovered: the band its bar draws is what tells the two apart, as it does behind
// a list's selected row.
#define SETTINGS_FOCUS_COLOR	Tokens::Text::Selected

// Focus on a setting that its parent has switched off. Still grey, because it
// still does nothing, but lighter than the rest: focus that disappeared as it
// crossed a greyed out row would read as the key having failed.
#define SETTINGS_FOCUS_DISABLED	Silver

// Controls whose width is not decided by their text. Dropdowns and text boxes
// grow together, from the first up to the second, to show the longest value of
// any of them whole.
#define SETTINGS_ENUM_WIDTH		120
#define SETTINGS_ENUM_MOST		160

// How many options a set's open list shows before it scrolls.
#define SETTINGS_SET_SHOWN		12
#define SETTINGS_NUMBER_WIDTH	44
#define SETTINGS_TEXT_WIDTH		120

// The rail and the value written after it. Wider than the other controls because
// what it has to show is a position along a range rather than a value on its own:
// at the enum's width the stops on a rail of half a dozen of them sit too close
// together to aim at.
#define SETTINGS_SLIDER_WIDTH	150

// The narrowest a rail is drawn once the window has been dragged in far enough
// that the row cannot hold all of it. The rail gives the width up rather than the
// label: a short rail is still a rail, while a label cut in half stops saying
// which setting it belongs to.
#define SETTINGS_SLIDER_MIN		60

// The least a column of sections is laid out at once there are two of them, which
// holds the longest name beside the widest control and its binding, and the gap
// between the two.
#define SETTINGS_COLUMN_LEAST	360
#define SETTINGS_COLUMN_GAP		Tokens::Space::XL

// The column bindings are drawn in, kept clear down the right edge of the panel.
//
// Without it a binding and a slider's value land on the same column drawn the
// same way, and a row reading 3 sits under one reading F5 as though it were
// another key. The column is measured rather than fixed, since how wide a binding
// reads is the game's to decide, and capped so that one long one cannot take the
// width the settings themselves need.
#define SETTINGS_HOTKEY_MAX		90
#define SETTINGS_HOTKEY_GAP		Tokens::Space::M

// Between a label and the control that belongs to it, which is what a control
// keeps clear when it gives up width rather than crowding the label.
#define SETTINGS_CONTROL_GAP	Tokens::Space::M

// A note is something to read rather than something to change, so it is drawn in
// the colour the old tabs used for the same kind of text. The cap on lines bounds
// how many Texthooks a note is built from; a note longer than that is cut rather
// than allowed to grow without limit.
#define SETTINGS_NOTE_COLOR		Tokens::Text::Label
#define SETTINGS_NOTE_GAP		Tokens::Space::XXS	// between a note's lines
#define SETTINGS_NOTE_LEAD		Tokens::Space::XS	// between a setting and a note under it
#define SETTINGS_NOTE_MAX_LINES	8

// The rail of pages. Its rows stand as far apart as a list's that is picked
// from does, and a name ends short of the end of the band behind its row.
#define SETTINGS_RAIL_ROW_PADDING	Tokens::Space::XS
#define SETTINGS_RAIL_ROW_END		Tokens::Space::S

// A list keeps a gutter for its scrollbar on its right, which already stands
// between its rows and the rule after it.
#define SETTINGS_RULE_GAP_BEFORE	Tokens::Space::XXS
#define SETTINGS_RULE_GAP_AFTER		Tokens::Space::M
#define SETTINGS_RULE_SPAN			(SETTINGS_RULE_GAP_BEFORE + 1 + SETTINGS_RULE_GAP_AFTER)

// The least a page is laid out in, which holds a name, the widest control that
// gives no width up, and a binding.
#define SETTINGS_PAGE_LEAST			320

// Between the dropdown that stands in for the rail and the page under it.
#define SETTINGS_CHOOSER_GAP		Tokens::Space::S

// Where the folded sections are kept, in the window's part of UI.ini.
#define SETTINGS_FOLDS_KEY			"Folded"
#define SETTINGS_FOLDS_MOST			2048

SettingsRowBar::SettingsRowBar(HookGroup* group, SettingsPanel* panel,
		unsigned int row) :
	Boxhook(group, 0, 0, 0, 0), panel(panel), row(row) {
}

// On the release, as every other control in the panel acts. Folding relays the
// rows below the bar out, but that no longer costs anything: the gesture is
// paired to the hook that took the press, so nothing that moves under the cursor
// can take the release.
bool SettingsRowBar::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (!InRange(x, y))
		return false;
	if (up)
		panel->ToggleRow(row);
	return true;
}

// Wide enough for the largest value the setting will take, so a ceiling in the
// thousands is not typed into a box that shows four digits. Measured the way the
// box measures itself, and never narrower than the minimum, since a box for a two
// digit number still has to look like a box.
static unsigned int NumberBoxWidth(unsigned int max) {
	unsigned int digits = 1;
	for (unsigned int at = max; at >= 10; at /= 10)
		digits++;
	unsigned int width = (digits * (unsigned int)Texthook::GetTextSize("A", Tokens::Type::Body).x) +
		(2 * INPUT_PADDING_X);
	return (width > SETTINGS_NUMBER_WIDTH) ? width : SETTINGS_NUMBER_WIDTH;
}

SettingsPanel::SettingsPanel(UI* ui) :
	UIPanel("Settings", ui),
	railWidth(0),
	chosen(0),
	narrow(false),
	shownHelp(-1),
	helpByKey(false),
	helpFocusRow(-1),
	helpMouseX(0),
	helpMouseY(0),
	focusRow(-1),
	foldsUnder(ui->GetConfigKey()),
	scrollToRow(-1),
	builtVersion(0),
	laidOutWidth(0),
	laidOutHeight(0),
	needsLayout(true) {

	typedef Flexhook::Rule Rule;

	char kept[SETTINGS_FOLDS_MOST];
	GetPrivateProfileString(foldsUnder.c_str(), SETTINGS_FOLDS_KEY, "", kept, sizeof(kept),
		std::string(BH::path + "UI.ini").c_str());
	folded = Settings::Layout::FoldsFromText(kept);

	// Nothing is measured here: the rail's width and the dropdown's wait for the
	// first draw, which is on the thread allowed to ask the game how wide text is.
	root = new Flexhook(tab, Flexhook::Column);
	root->SetPadding(UI_CONTENT_MARGIN, 0, UI_CONTENT_MARGIN, FOOTER_RULE_CLEARANCE);

	top = root->Add(new Flexhook(root->GetContent(), Flexhook::Row));
	top->SetPadding(0, 0, 0, SETTINGS_CHOOSER_GAP);
	chooser = top->Add(new Combohook(top->GetContent(), 0, 0, 0, &chosen,
		std::vector<std::string>()), Rule::Kept());

	Flexhook* body = root->Add(new Flexhook(root->GetContent(), Flexhook::Row), Rule::Grow());
	body->SetAlign(Flex::AlignStretch);

	side = body->Add(new Flexhook(body->GetContent(), Flexhook::Row));
	side->SetAlign(Flex::AlignStretch);
	railPane = side->Add(new Flexhook(side->GetContent(), Flexhook::Column), Rule::Fixed(0));
	rail = railPane->Add(new Listhook(railPane->GetContent(), 0, 0, 0, 0), Rule::Grow());
	rail->SetRowPadding(SETTINGS_RAIL_ROW_PADDING);
	// Gold is what can be clicked, and white on a band is the page in hand, as
	// the session window's list of sessions has it.
	std::vector<ListColumn> columns;
	columns.push_back(ListColumn("", 0, 1, 0, Tokens::Text::Action, Tokens::Text::Selected));
	rail->SetColumns(columns);

	side->AddSpace(SETTINGS_RULE_GAP_BEFORE);
	side->AddDivider();
	side->AddSpace(SETTINGS_RULE_GAP_AFTER);

	box = body->Add(new Scrollhook(body->GetContent(), 0, 0, 0, 0),
		Rule::Grow(1, SETTINGS_PAGE_LEAST));

	// Placed and switched on by UpdateHelp().
	helpTip = new Tooltiphook(InGame, 0, 0);
	helpTip->SetActive(false);
}

SettingsPanel::~SettingsPanel() {
	// The root owns the rail and the box, and the box every control that was put
	// in a row, so there is nothing else to take down here.
	delete root;
	delete helpTip;
}

// The margins and the least a page is laid out in: the rail is given up before
// the page is.
unsigned int SettingsPanel::GetMinWidth() {
	return 2 * UI_CONTENT_MARGIN + SETTINGS_PAGE_LEAST;
}

bool SettingsPanel::RailFits() {
	return tab->GetXSize() >= 2 * UI_CONTENT_MARGIN + railWidth + SETTINGS_RULE_SPAN +
		SETTINGS_PAGE_LEAST;
}

std::string SettingsPanel::GetSearchPlaceholder() {
	return "Search all settings";
}

// Counted in settings rather than rows: the headings and notes between them are
// not things anyone came looking for.
//
// Against every page while a search is running and against the one in hand
// otherwise. A match is a setting the search itself found: a heading shown for
// what is under it is not one, though it carries a switch.
std::string SettingsPanel::GetStatus() {
	unsigned int total = 0, matching = 0;
	for (unsigned int i = 0; i < rows.size(); i++) {
		if (!IsSetting(rows[i]))
			continue;
		if (query.empty() && rows[i].page.compare(page) != 0)
			continue;
		// A search counts a setting once, by its own row.
		if (!query.empty() && rows[i].mirrorOf >= 0)
			continue;
		total++;
		if (!query.empty() && Settings::Search::Matches(words, rows[i].found))
			matching++;
	}

	char line[64];
	if (query.length() > 0)
		sprintf_s(line, sizeof(line), "%u of %u settings", matching, total);
	else
		sprintf_s(line, sizeof(line), "%u %s%s", total,
			page.compare(Settings::Layout::HotkeysPage()) == 0 ? "hotkey" : "setting",
			(total == 1) ? "" : "s");
	return line;
}

// A heading that switches its section is that switch's setting. A note, a link
// and the row a HUD's appearance opens from set nothing themselves.
bool SettingsPanel::IsSetting(const Row& row) {
	if (row.master)
		return true;
	if (!row.setting)
		return false;
	switch (row.setting->kind) {
		case Settings::KindNote:
		case Settings::KindHudStyle:
		case Settings::KindLink:
			return false;
		default:
			return true;
	}
}

const Settings::Descriptor* SettingsPanel::About(const Row& row) {
	return row.setting ? row.setting : row.master;
}

// A heading is reachable while it folds, and one with a switch always. Any other
// is a label and nothing more during a search, and focus steps over it the way it
// steps over a note.
bool SettingsPanel::IsFocusable(const Row& row) {
	if (IsSetting(row))
		return true;
	if (row.setting && row.setting->kind == Settings::KindLink)
		return true;
	return Opens(row) && FoldingActive();
}

bool SettingsPanel::Opens(const Row& row) {
	return row.heading || row.sample;
}

bool SettingsPanel::IsShut(const Row& row) {
	if (row.heading)
		return IsHeadingFolded(row);
	return row.sample && opened.count(row.setting->key) == 0;
}

bool SettingsPanel::IsPutAway(const Row& row) {
	return row.under >= 0 && IsShut(rows[row.under]);
}

void SettingsPanel::AddHeadingRow(HookGroup* content, const std::string& page,
		Settings::Section section, const std::string& title, const std::string& fold,
		const Settings::Descriptor* master) {
	Row row;
	row.page = page;
	row.section = section;
	row.title = title;
	row.fold = fold;
	row.heading = true;
	row.master = master;
	row.line = new Flexhook(content, Flexhook::Row);
	row.line->SetAlign(Flex::AlignCenter);
	HookGroup* on = row.line->GetContent();

	// The marker says which way the heading is folded, and is given the column
	// the label starts past.
	row.marker = row.line->Add(new Iconhook(on, GroupMarkerIcon(false), UI_GROUP_MARKER_SIZE),
		Flexhook::Rule::Fixed((int)GroupLabelOffset()));

	// What switches the section, a tick before its title as a tick is before the
	// name of every setting, so it is read as the section's switch rather than
	// taken for one of the values down the far side. Its binding is in the
	// column the bindings under it are in. Placed by its text, which it has none
	// of, rather than centred, so it stands against the title as a tick does
	// against the name of a setting.
	const bool toggle = master && (master->kind == Settings::KindToggle);
	if (master) {
		row.control = row.line->Add(new Checkhook(on, 0, 0,
			toggle ? &master->toggleValue->state : master->boolValue, ""),
			Flexhook::Rule().Aligned(Flex::AlignText));
		row.line->AddSpace(CHECK_LABEL_GAP);
	}

	// Set as it is laid out, since what a heading reads as depends on whether a
	// search is running.
	row.label = row.line->Add(new Texthook(on, 0, 0, ""));
	row.label->SetColor(Tokens::Text::Heading);

	row.line->AddSpace(UI_GROUP_COUNT_GAP);
	row.count = row.line->Add(new Texthook(on, 0, 0, ""));
	row.count->SetColor(Tokens::Text::Muted);

	if (master) {
		if (toggle) {
			row.line->AddSpace(SETTINGS_HOTKEY_GAP, 1);
			row.hotkey = row.line->Add(new Keyhook(on, 0, 0, &master->toggleValue->toggle, ""));
		}
		row.found.own = ToLower(master->label + " " + master->key);
		row.found.place = ToLower(page + " " + title);
		row.found.about = ToLower(master->help);
		byKey[master->key] = (unsigned int)rows.size();
	}

	// The bar is what a click on the heading lands on. It is placed by hand,
	// across the whole of the row, and built last: hooks are offered a click in
	// the order they were built, so the switch and the binding get theirs.
	row.bar = new SettingsRowBar(on, this, (unsigned int)rows.size());

	rows.push_back(row);
}

// A control per setting, built once. What each kind gets follows from what the
// game already used for it, so a setting looks the way it always did even though
// nothing places it by hand any more.
//
// Every page's settings, not only the one in hand: a search crosses the pages,
// and a result has to be a control the user can reach for rather than a line of
// text saying where one is. Which of them are on screen is the filter's business.
void SettingsPanel::Build() {
	builtVersion = Settings::Version();
	// Not just the rows: the controls themselves go, or the previous set would
	// linger in the box, drawn by nothing and still clickable where it was.
	box->ClearContents();
	rows.clear();
	byKey.clear();
	bound.clear();
	boundKeys.clear();
	shared.clear();
	focusRow = -1;

	HookGroup* content = box->GetContent();

	pages.clear();
	for (const Settings::Layout::Page& listed : Settings::Layout::Pages()) {
		unsigned int before = (unsigned int)rows.size();
		for (Settings::Section section : listed.sections)
			BuildSection(content, listed.name, section);
		if (rows.size() > before)
			pages.push_back(listed);
	}
	BuildHotkeys(content);
	FitDropdowns();

	BuildRail();
	if (PageIndex(page) < 0)
		page = pages.empty() ? std::string() : pages[0].name;

	// Every kind's name is coloured in one place, so a row starts out the colour
	// it will go on being drawn in.
	ApplyFocusColors();

	ApplyFilter();
	needsLayout = true;
}

// Measured here, on the draw thread, which is the one allowed to ask how wide
// text is. One width for all of them, so their left edges read down a column
// as the rows' names do, and the text boxes with them for the same reason.
void SettingsPanel::FitDropdowns() {
	unsigned int width = SETTINGS_ENUM_WIDTH;
	for (const Row& row : rows) {
		if (row.setting && row.setting->kind == Settings::KindEnum && row.control)
			width = (std::max)(width, row.control->GetNaturalXSize());
	}
	width = (std::min)(width, (unsigned int)SETTINGS_ENUM_MOST);

	for (Row& row : rows) {
		if (!row.setting || !row.control || row.mirrorOf >= 0)
			continue;
		if (row.setting->kind != Settings::KindEnum && row.setting->kind != Settings::KindText &&
				row.setting->kind != Settings::KindSet)
			continue;
		row.line->SetRule(row.control, Flexhook::Rule::Fixed((int)width));
	}
}

// A second row for every binding, which sets the same key as the first. Under
// the name of the page the binding is set on, and by the setting's own name,
// which a section's switch has though its heading does not say it.
void SettingsPanel::BuildHotkeys(HookGroup* content) {
	const std::string hotkeys = Settings::Layout::HotkeysPage();
	const unsigned int own = (unsigned int)rows.size();
	int heading = -1;
	std::string from;
	for (unsigned int at = 0; at < own; at++) {
		if (!rows[at].hotkey)
			continue;
		bound.push_back(at);
		if (heading < 0 || rows[at].page.compare(from) != 0) {
			from = rows[at].page;
			heading = (int)rows.size();
			AddHeadingRow(content, hotkeys, Settings::Section::Count, from,
				Settings::Layout::HotkeysFoldName(from), NULL);
		}

		const Settings::Descriptor* setting = About(rows[at]);
		Row row;
		row.setting = setting;
		row.mirrorOf = (int)at;
		row.page = hotkeys;
		row.fold = rows[heading].fold;
		row.headingRow = heading;
		row.line = new Flexhook(content, Flexhook::Row);
		row.line->SetTextLine(SETTINGS_TEXT_LINE);
		HookGroup* on = row.line->GetContent();
		row.line->AddSpace(SETTINGS_NAME_INSET);
		row.label = row.line->Add(new Texthook(on, 0, 0, "%s", setting->label.c_str()));
		row.line->AddSpace(SETTINGS_CONTROL_GAP, 1);
		row.hotkey = row.line->Add(new Keyhook(on, 0, 0,
			setting->kind == Settings::KindToggle ? &setting->toggleValue->toggle : setting->intValue,
			""));
		rows.push_back(row);
	}

	if (rows.size() > own) {
		Settings::Layout::Page page;
		page.group = pages.back().group;
		page.name = hotkeys;
		pages.push_back(page);
	}
}

// Which bindings are on a key another has too. Worked out again only where a
// key has changed, which also makes the column the keys are drawn in as wide as
// they now read.
void SettingsPanel::MarkSharedKeys() {
	std::vector<unsigned int> keys;
	for (unsigned int row : bound)
		keys.push_back(rows[row].hotkey->GetKey());
	if (keys == boundKeys)
		return;
	boundKeys = keys;

	const std::vector<std::vector<size_t>> sharing = Settings::Bindings::Sharing(keys);
	shared.clear();
	for (size_t i = 0; i < bound.size(); i++) {
		rows[bound[i]].hotkey->SetShared(!sharing[i].empty());
		for (size_t other : sharing[i])
			shared[bound[i]].push_back(bound[other]);
	}
	for (Row& row : rows) {
		if (row.mirrorOf >= 0)
			row.hotkey->SetShared(shared.count((unsigned int)row.mirrorOf) > 0);
	}
	shownHelp = -1;
	needsLayout = true;
}

// The others by name and by the page each is set on, since two of them can be
// pages apart.
std::string SettingsPanel::SharedText(unsigned int row) {
	const unsigned int own = rows[row].mirrorOf >= 0 ? (unsigned int)rows[row].mirrorOf : row;
	const std::map<unsigned int, std::vector<unsigned int>>::iterator found = shared.find(own);
	if (found == shared.end())
		return std::string();
	std::string text = "Also on this key: ";
	for (size_t i = 0; i < found->second.size(); i++) {
		const Row& other = rows[found->second[i]];
		text += (i ? ", " : "") + About(other)->label + " (" + other.page + ")";
	}
	return text;
}

// Under the captions of their groups, which fold as a list's headings do. As
// wide as the longest name it has to say, so the rule after it stays put as the
// pages are turned.
void SettingsPanel::BuildRail() {
	std::vector<ListRow> listed;
	std::vector<std::string> names;
	railPages.clear();
	unsigned int widest = 0;
	std::string group;
	for (unsigned int i = 0; i < pages.size(); i++) {
		names.push_back(pages[i].name);
		if (pages[i].group.compare(group) != 0) {
			group = pages[i].group;
			listed.push_back(ListRow({ group }, true));
			railPages.push_back(-1);
		}
		listed.push_back(ListRow({ pages[i].name }));
		railPages.push_back((int)i);
		widest = (std::max)(widest,
			(unsigned int)Texthook::GetTextSize(pages[i].name, Tokens::Type::Body).x);
	}
	rail->SetRows(listed);

	railWidth = GroupLabelOffset() + rail->GetGroupIndent() + widest +
		SETTINGS_RAIL_ROW_END + rail->GetGutterWidth();
	side->SetRule(railPane, Flexhook::Rule::Fixed((int)railWidth));

	chooser->SetOptions(names);
	chooser->SetXSize(chooser->GetNaturalXSize());

	// A page opens with a heading, which is taller than a row of the rail, and
	// both write in the middle of their height: the rail starts lower by half the
	// difference, so its first caption is level with the heading beside it.
	const unsigned int row = rail->GetRowHeight();
	railPane->SetPadding(0, SETTINGS_HEADING_HEIGHT > row ?
		(int)(SETTINGS_HEADING_HEIGHT - row) / 2 : 0, 0, 0);
}

int SettingsPanel::PageIndex(const std::string& name) {
	for (unsigned int i = 0; i < pages.size(); i++) {
		if (pages[i].name.compare(name) == 0)
			return (int)i;
	}
	return -1;
}

void SettingsPanel::ShowPage(const std::string& name) {
	if (PageIndex(name) < 0 || name.compare(page) == 0)
		return;
	page = name;
	focusRow = -1;
	box->SetScrollRow(0);
	ApplyFilter();
}

int SettingsPanel::RailRow(const std::string& name) {
	for (unsigned int row = 0; row < railPages.size(); row++) {
		if (railPages[row] >= 0 && pages[railPages[row]].name.compare(name) == 0)
			return (int)row;
	}
	return -1;
}

// Unfolds the caption the page is under, since a row that is folded away cannot
// be the one selected.
void SettingsPanel::TurnTo(int index) {
	if (index < 0 || index >= (int)pages.size())
		return;
	const int row = RailRow(pages[index].name);
	rail->SetGroupFolded(rail->GetGroupRowFor(row), false);
	rail->SetSelectedRow(row);
}

// The dropdown is set to the page in hand once the rail has been followed, so
// where it says another, another was picked from it.
void SettingsPanel::FollowChooser() {
	if (narrow && (int)chosen != PageIndex(page))
		TurnTo((int)chosen);
}

// The rail's selection is the page in hand, so the page follows it wherever it
// is moved from: a click, the arrows with the keyboard on the rail, or the
// dropdown that stands in for it. A caption
// can be selected too, by the arrows on their way past it, and changes nothing.
//
// While a search is showing every page's settings none of them is the one in
// hand: Search() lets go of the selection, and a page picked after that is asked
// for in place of the search.
void SettingsPanel::FollowRail() {
	const int wanted = RailRow(page);
	const int selected = rail->GetSelectedRow();
	const bool picked = selected >= 0 && selected < (int)railPages.size();
	if (picked && railPages[selected] < 0)
		return;

	if (!query.empty()) {
		if (picked) {
			ShowPage(pages[railPages[selected]].name);
			if (onEndSearch)
				onEndSearch();
		}
		return;
	}

	if (picked && selected != wanted) {
		ShowPage(pages[railPages[selected]].name);
		return;
	}

	// Nothing selected is a row clicked a second time, which lets go of a list's
	// selection, or a search just ended. A page whose caption is folded has no
	// row to select, and stays the page in hand all the same.
	if (!picked && wanted >= 0 && !rail->IsGroupFolded(rail->GetGroupRowFor(wanted)))
		rail->SetSelectedRow(wanted);
}

void SettingsPanel::BuildSection(HookGroup* content, const std::string& page,
		Settings::Section section) {
	std::vector<const Settings::Descriptor*> settings = Settings::In(section);
	if (settings.empty())
		return;

	std::vector<Settings::Layout::Member> members;
	for (const Settings::Descriptor* setting : settings) {
		// A link has no value for a switch to govern, as a note has none.
		Settings::Layout::Member member = { setting->key, setting->parent,
			setting->kind == Settings::KindBool || setting->kind == Settings::KindToggle,
			setting->kind == Settings::KindNote || setting->kind == Settings::KindLink };
		members.push_back(member);
	}
	const int master = Settings::Layout::MasterOf(members);

	const std::string fold = Settings::Layout::FoldName(section);
	int heading = (int)rows.size();
	AddHeadingRow(content, page, section, Settings::Layout::Of(section).section, fold,
		master < 0 ? NULL : settings[master]);

	for (unsigned int i = 0; i < settings.size(); i++) {
		// The heading is the row of the setting that switches the section.
		if ((int)i == master)
			continue;
		const Settings::Descriptor* setting = settings[i];

		typedef Flexhook::Rule Rule;
		const bool note = (setting->kind == Settings::KindNote);

		Row row;
		row.setting = setting;
		row.page = page;
		row.section = section;
		row.fold = fold;
		row.headingRow = heading;
		// A link is found by where it goes as well as by what is set there. The
		// row an appearance opens from is found by nothing: what a search shows
		// is the settings under it.
		if (setting->kind != Settings::KindHudStyle) {
			row.found.own = ToLower(setting->label + " " +
				(setting->kind == Settings::KindLink ? setting->action : setting->key));
			row.found.place = ToLower(page + " " + Settings::Layout::Of(section).section);
			row.found.about = ToLower(setting->help);
		}
		// Set in under what it depends on only where that is in the same section:
		// a setting can hang off a switch that is on another page, which still
		// greys it out, and an indent under nothing would say it hung off the row
		// that happened to be above it. What hangs off the heading's own switch
		// is under the heading already.
		if (setting->parent.length() > 0) {
			const std::map<std::string, unsigned int>::iterator above =
				byKey.find(setting->parent);
			if (above != byKey.end() && rows[above->second].section == section &&
					!rows[above->second].heading) {
				row.indent = SETTINGS_INDENT + rows[above->second].indent;
				// Part of an appearance, and found by that word as well as its own.
				if (rows[above->second].sample) {
					row.under = (int)above->second;
					row.found.own += " " + ToLower(rows[above->second].setting->label);
				}
			}
		}
		row.line = new Flexhook(content, note ? Flexhook::Column : Flexhook::Row);
		if (!note)
			row.line->SetTextLine(SETTINGS_TEXT_LINE);
		HookGroup* on = row.line->GetContent();

		// How the control shares the row, where it has a width that is not its
		// text's.
		Rule controlRule;

		switch (setting->kind) {
			case Settings::KindBool:
				row.control = new Checkhook(on, 0, 0, setting->boolValue,
					"%s", setting->label.c_str());
				break;

			case Settings::KindToggle:
				row.control = new Checkhook(on, 0, 0,
					&setting->toggleValue->state, "%s", setting->label.c_str());
				row.hotkey = new Keyhook(on, 0, 0,
					&setting->toggleValue->toggle, "");
				break;

			case Settings::KindKey:
				row.hotkey = new Keyhook(on, 0, 0, setting->intValue, "");
				row.label = new Texthook(on, 0, 0, "%s", setting->label.c_str());
				break;

			case Settings::KindEnum:
				row.label = new Texthook(on, 0, 0, "%s", setting->label.c_str());
				row.control = new Combohook(on, 0, 0, SETTINGS_ENUM_WIDTH,
					setting->intValue, setting->options);
				((Combohook*)row.control)->SetOptionColors(setting->optionColors);
				((Combohook*)row.control)->SetOptionValues(setting->optionValues);
				controlRule = Rule::Fixed(SETTINGS_ENUM_WIDTH);
				break;

			case Settings::KindColor:
				row.control = new Colorhook(on, 0, 0, setting->intValue,
					"%s", setting->label.c_str());
				((Colorhook*)row.control)->SetSwatch(setting->swatch);
				if (setting->opacityValue)
					((Colorhook*)row.control)->SetOpacity(setting->opacityValue,
						setting->opacitySteps);
				break;

			case Settings::KindNumber: {
				const unsigned int width = NumberBoxWidth(setting->numberMax);
				row.label = new Texthook(on, 0, 0, "%s", setting->label.c_str());
				row.control = new Inputhook(on, 0, 0, width,
					"%u", setting->intValue ? *setting->intValue : 0);
				((Inputhook*)row.control)->SetCompact(true);
				controlRule = Rule::Fixed((int)width);
				break;
			}

			case Settings::KindSlider:
				// A setting with a switch as well as a value is named by the
				// switch, so its box is in the column every other checkbox is in.
				// One without is named by a label like every other valued setting.
				if (setting->boolValue)
					row.nameSwitch = new Checkhook(on, 0, 0, setting->boolValue,
						"%s", setting->label.c_str());
				else
					row.label = new Texthook(on, 0, 0, "%s",
						setting->label.c_str());
				row.control = new Sliderhook(on, 0, 0, SETTINGS_SLIDER_WIDTH,
					setting->intValue, setting->numberMin, setting->numberMax,
					setting->numberStep, setting->unit);
				// The rail is told which bool the switch holds so that it can go
				// inert and say Off while it is unset.
				if (setting->boolValue)
					((Sliderhook*)row.control)->SetSwitch(setting->boolValue);
				// A rail gives up width where the row runs short of it: it is the
				// widest control in the panel, so it is the one that runs out of
				// room first as the window is dragged in.
				controlRule = Rule::Fixed(SETTINGS_SLIDER_WIDTH);
				controlRule.shrink = 1;
				controlRule.least = SETTINGS_SLIDER_MIN;
				break;

			case Settings::KindText:
				row.label = new Texthook(on, 0, 0, "%s", setting->label.c_str());
				row.control = new Inputhook(on, 0, 0, SETTINGS_TEXT_WIDTH, "%s",
					setting->textValue ? setting->textValue->c_str() : "");
				// Selected rather than cleared: a name worth keeping stays readable
				// until it is typed over, and backspace still edits it.
				((Inputhook*)row.control)->SetSelectOnFocus(true);
				((Inputhook*)row.control)->SetCompact(true);
				controlRule = Rule::Fixed(SETTINGS_TEXT_WIDTH);
				break;

			// As wide as the dropdowns, whatever its options are called: its list
			// hangs as wide as the longest of them, and the box says how many are
			// chosen where their names do not fit.
			case Settings::KindSet:
				row.label = new Texthook(on, 0, 0, "%s", setting->label.c_str());
				row.control = new MultiCombohook(on, 0, 0, SETTINGS_ENUM_WIDTH,
					setting->options, setting->unset);
				((MultiCombohook*)row.control)->SetMaxVisible(SETTINGS_SET_SHOWN);
				if (setting->searchable)
					((MultiCombohook*)row.control)->SetSearchable();
				controlRule = Rule::Fixed(SETTINGS_ENUM_WIDTH);
				break;

			case Settings::KindHudStyle:
				// The arrow, the name and the style as the HUD draws it, each in
				// the middle of a row that is as tall as that style comes to.
				row.marker = new Iconhook(on, GroupMarkerIcon(true), UI_GROUP_MARKER_SIZE);
				row.label = new Texthook(on, 0, 0, "%s", setting->label.c_str());
				row.sample = new HudSamplehook(on, setting->hudStyle, setting->hudFigures);
				row.control = row.sample;
				row.line->SetAlign(Flex::AlignCenter);
				break;

			case Settings::KindLink:
				row.label = new Texthook(on, 0, 0, "%s", setting->label.c_str());
				row.control = new Buttonhook(on, 0, 0, Tokens::Size::Control, setting->action);
				row.control->SetOnClick(setting->open);
				break;

			case Settings::KindNote:
				// A line at a time, up to the cap. Which of them carry text is
				// decided as it is laid out, since that depends on the width.
				row.line->SetGap(SETTINGS_NOTE_GAP);
				for (unsigned int line = 0; line < SETTINGS_NOTE_MAX_LINES; line++) {
					Texthook* text = row.line->Add(new Texthook(on, 0, 0, ""));
					text->SetColor(SETTINGS_NOTE_COLOR);
					row.noteLines.push_back(text);
				}
				break;
		}

		// The name at the start of the row, and what changes it against the far
		// end, so a control tracks the window rather than sitting at a column
		// somebody once measured. A binding is last, in the column kept for them.
		if (!note) {
			Hook* named = NamedHook(row);
			if (row.marker) {
				row.line->AddSpace(SETTINGS_OPENER_INSET);
				row.line->AddChild(row.marker,
					Rule::Fixed(SETTINGS_NAME_INSET - SETTINGS_OPENER_INSET));
			} else if (row.label) {
				row.line->AddSpace(SETTINGS_NAME_INSET);
			}
			if (named)
				row.line->AddChild(named, Rule());
			row.line->AddSpace(SETTINGS_CONTROL_GAP, 1);
			if (row.control && row.control != named)
				row.line->AddChild(row.control, controlRule);
			if (row.hotkey)
				row.line->AddChild(row.hotkey, Rule());
		}

		// Built last, as a heading's is, and across a row with nothing else on
		// it that takes a click.
		if (row.sample)
			row.bar = new SettingsRowBar(on, this, (unsigned int)rows.size());

		if (setting->key.length() > 0)
			byKey[setting->key] = (unsigned int)rows.size();
		rows.push_back(row);
	}
}

// The section alone on its own page, since the rail is already saying which
// page that is. While a search is running the results come from every page, so
// each heading says which one its rows are on.
std::string SettingsPanel::HeadingText(const Row& row) {
	if (query.empty())
		return row.title;
	return row.page + SETTINGS_HEADING_SEPARATOR + row.title;
}

// Whether the row is folded away under its heading. A heading is never folded by
// itself: what folds is everything under it.
bool SettingsPanel::IsFolded(const Row& row) {
	if (!FoldingActive() || row.headingRow < 0)
		return false;
	return folded.count(row.fold) > 0;
}

// Whether the heading itself is shut, which is a different question from whether
// a row is hidden by one.
bool SettingsPanel::IsHeadingFolded(const Row& row) {
	return row.heading && folded.count(row.fold) > 0;
}

// What a folded heading says it is hiding. Settings rather than rows: the notes
// and the headings between them are not what anyone is counting, and a number
// larger than the controls that appear when it is opened would read as wrong.
unsigned int SettingsPanel::SettingsUnder(int headingRow) {
	unsigned int count = 0;
	for (unsigned int i = 0; i < rows.size(); i++) {
		if (rows[i].headingRow == headingRow && IsSetting(rows[i]))
			count++;
	}
	return count;
}

void SettingsPanel::ToggleHeading(unsigned int row) {
	const std::string& fold = rows[row].fold;
	if (folded.count(fold) > 0)
		folded.erase(fold);
	else
		folded.insert(fold);
	KeepFolds();
}

void SettingsPanel::ToggleRow(unsigned int row) {
	if (row >= rows.size() || !Opens(rows[row]) || !FoldingActive())
		return;

	if (rows[row].heading) {
		ToggleHeading(row);
	} else {
		const std::string& key = rows[row].setting->key;
		if (opened.count(key) > 0)
			opened.erase(key);
		else
			opened.insert(key);
	}

	// The row that was clicked stays where it was clicked, so what is under it
	// opens under the cursor rather than the panel jumping. Not a reset to the
	// top: a fold is the same list, unlike a new query.
	//
	// Where the keyboard ends up is the caller's: a key that folds a section is on
	// the heading afterwards, while a mouse that has folded one leaves nothing
	// behind it, the way a list leaves a heading it was clicked on unselected.
	scrollToRow = (int)row;
	ApplyFilter();
}

void SettingsPanel::KeepFolds() {
	WritePrivateProfileString(foldsUnder.c_str(), SETTINGS_FOLDS_KEY,
		Settings::Layout::FoldsToText(folded).c_str(),
		std::string(BH::path + "UI.ini").c_str());
}

// What is on screen: the page in hand, or - while a search is running - whatever
// matched it, from every page.
//
// A heading is shown when something under it was found, so that a result keeps
// the name of the section it lives in however few of that section's settings
// matched. Its name, and its page's, are matched as where each setting under it
// is rather than as a row of their own: a search for a section brings back its
// settings, and one with other words narrows them. One that switches its
// section is found as that setting is, and is shown with nothing under it
// unless they are found too.
void SettingsPanel::ApplyFilter() {
	std::vector<bool> wanted(rows.size(), false);
	for (unsigned int i = 0; i < rows.size(); i++) {
		const Row& row = rows[i];

		if (query.empty()) {
			if (row.page.compare(page) != 0)
				continue;
			// A heading is the only way back to what it is folding, so it stays on
			// screen whether or not anything under it does.
			wanted[i] = row.heading || (!IsFolded(row) && !IsPutAway(row));
			continue;
		}

		// A heading with no switch has nothing to be found by.
		if (!Settings::Search::Matches(words, row.found))
			continue;
		wanted[i] = true;
		if (row.headingRow >= 0)
			wanted[row.headingRow] = true;
	}

	shown.clear();
	for (unsigned int i = 0; i < rows.size(); i++) {
		if (wanted[i])
			shown.push_back(i);
	}
	// Keep the setting the user was on if it survived the filter. A heading it
	// was on is let go of once a search starts: it is still on screen, but it is a
	// label for as long as the query lasts and there is nothing there to press.
	if (focusRow >= 0 && (FocusPosition() < 0 || !IsFocusable(rows[focusRow])))
		focusRow = -1;
	needsLayout = true;
}

unsigned int SettingsPanel::MeasureHotkeyColumn() {
	unsigned int column = 0;
	for (unsigned int i = 0; i < rows.size(); i++) {
		const Row& row = rows[i];
		if (!row.hotkey)
			continue;
		// Only what this page could show, until a search widens the panel to all
		// of them.
		if (query.empty() && row.page.compare(page) != 0)
			continue;
		unsigned int needed = row.hotkey->GetContentWidth();
		if (needed > column)
			column = needed;
	}
	return (column > SETTINGS_HOTKEY_MAX) ? SETTINGS_HOTKEY_MAX : column;
}

// What a row says and how far in it starts, for the width it is laid in.
void SettingsPanel::SizeRow(unsigned int at, unsigned int width, unsigned int hotkeyColumn) {
	Row& row = rows[at];
	// What is under a heading sits in from the heading's own text, as the rows
	// under a list's heading do. A part of an appearance is set in under a row a
	// search never shows, so in a search it starts where that row would.
	const unsigned int indent = (row.under >= 0 && !query.empty()) ?
		rows[row.under].indent : row.indent;
	const unsigned int left = indent +
		(row.heading ? 0 : GroupLabelOffset() + UI_GROUP_INDENT);

	// A binding is drawn at the column's full width rather than at its own, so a
	// page of them reads as one column of keys rather than as a ragged edge.
	// Every other row keeps that column clear.
	if (row.hotkey)
		row.line->SetRule(row.hotkey, Flexhook::Rule::Fixed((int)hotkeyColumn));
	const unsigned int right = (row.hotkey || !hotkeyColumn) ? 0 :
		(hotkeyColumn + SETTINGS_HOTKEY_GAP);

	if (row.heading) {
		// A heading carries its own furniture, and only while it folds: during
		// a search it is a plain label, since a marker beside a heading that
		// will not answer a click would be saying something untrue. The label
		// still starts past the empty column, so nothing moves as a search
		// comes and goes.
		const bool folds = FoldingActive();
		const bool shut = folds && IsHeadingFolded(row);
		row.label->SetText("%s", HeadingText(row).c_str());
		row.bar->SetActive(folds);
		row.bar->SetXSize(width);
		row.bar->SetYSize(SETTINGS_HEADING_HEIGHT);
		row.marker->SetActive(folds);
		row.marker->SetIcon(GroupMarkerIcon(shut));

		// Only where it is folded, and only where there is something to
		// count: a heading over nothing but notes would otherwise read [0].
		const unsigned int under = shut ? SettingsUnder((int)at) : 0;
		const std::string hidden = under ? GroupCountText(under) : std::string();
		row.count->SetText("%s", hidden.c_str());
		row.count->SetActive(!hidden.empty());
		row.height = SETTINGS_HEADING_HEIGHT;
		row.line->SetPadding(left + (folds ? 0 : GroupLabelOffset()),
			SETTINGS_HEADING_LEAD, row.master ? right : 0, 0);
		return;
	}

	if (row.setting->kind == Settings::KindNote) {
		// A note is as tall as its text needs, which depends on the width, so
		// its lines are worked out here rather than when it was built. A line
		// with nothing to say is put away, so a shorter note leaves nothing
		// of the longer one it replaced behind.
		const unsigned int room = (width > left) ? (width - left) : 0;
		const std::vector<std::string> lines =
			Texthook::Wrap(row.setting->label, room, Tokens::Type::Body);
		for (unsigned int line = 0; line < row.noteLines.size(); line++) {
			const bool said = line < lines.size();
			row.noteLines[line]->SetText("%s", said ? lines[line].c_str() : "");
			row.noteLines[line]->SetActive(said);
		}
		// A setting's row is filled to its foot by its box, where a heading and
		// another note end clear of what follows them.
		const bool underSetting = at > 0 && rows[at - 1].setting &&
			!rows[at - 1].heading && rows[at - 1].setting->kind != Settings::KindNote;
		row.line->SetPadding(left, underSetting ? SETTINGS_NOTE_LEAD : 0, 0, 0);
		row.height = row.line->GetNaturalYSize() + SETTINGS_NOTE_GAP;
		return;
	}

	// An appearance is as tall as its style is drawn, with a little clear of the
	// rows either side, and what is on it stands in the middle of that.
	if (row.sample) {
		row.sample->Measure();
		row.marker->SetIcon(GroupMarkerIcon(IsShut(row)));
		row.line->SetPadding(left, 0, right, 0);
		const unsigned int tall = row.line->GetNaturalYSize() + 2 * SETTINGS_SAMPLE_CLEAR;
		row.height = (tall > SETTINGS_ROW_HEIGHT) ? tall : SETTINGS_ROW_HEIGHT;
		row.bar->SetXSize(width);
		row.bar->SetYSize(row.height);
		return;
	}

	// Never less than the standard line, and more where what is on the row
	// needs it: a control that reached past the row would be drawn over its
	// neighbour below and take the clicks meant for it. What is on it starts the
	// same way down every row, where a box is centred in the standard line,
	// rather than in the middle of what is left: what is left differs with what
	// is on the row, and the text would step up and down the page with it.
	row.line->SetPadding(left, SETTINGS_ROW_LEAD, right, 0);
	const unsigned int needed = row.line->GetNaturalYSize();
	row.height = (needed > SETTINGS_ROW_HEIGHT) ? needed : SETTINGS_ROW_HEIGHT;
}

void SettingsPanel::Relayout() {
	laidOutWidth = box->GetXSize();
	laidOutHeight = box->GetYSize();
	needsLayout = false;

	// A row that the filter has dropped is not drawn, but it would still be
	// clicked where it used to be, so it is switched off rather than just left out
	// of the layout. The box switches the ones it is given back on.
	for (unsigned int i = 0; i < rows.size(); i++)
		rows[i].line->SetActive(false);

	box->ClearRows();
	const unsigned int contentWidth = box->GetContentWidth();
	const bool two = contentWidth >= 2 * SETTINGS_COLUMN_LEAST + SETTINGS_COLUMN_GAP;
	const unsigned int columnWidth = two ?
		(contentWidth - SETTINGS_COLUMN_GAP) / 2 : contentWidth;

	// The column bindings are drawn in. Nothing where no binding is on offer, so
	// a page that binds nothing gives the column to its settings.
	const unsigned int hotkeyColumn = MeasureHotkeyColumn();

	// The sections on screen, each the rows of it that are shown with its heading
	// first, and how tall it is with nothing folded. A search shows what it
	// found and nothing else, so there a section is as tall as what is shown of
	// it.
	struct Block {
		std::vector<unsigned int> lines;
		int open;
		Block() : open(0) {};
	};
	std::vector<Block> blocks;
	std::vector<bool> isShown(rows.size(), false);
	for (unsigned int at : shown)
		isShown[at] = true;
	for (unsigned int at = 0; at < rows.size(); at++) {
		const bool here = query.empty() ? rows[at].page.compare(page) == 0 : isShown[at];
		if (!here)
			continue;
		if (rows[at].heading)
			blocks.push_back(Block());
		if (blocks.empty())
			continue;
		SizeRow(at, columnWidth, hotkeyColumn);
		blocks.back().open += (int)rows[at].height;
		if (isShown[at])
			blocks.back().lines.push_back(at);
	}

	// Which column each section is in. Broken on the heights the sections have
	// open, so a fold shortens its column and leaves every heading in its own.
	std::vector<int> heights;
	for (const Block& block : blocks)
		heights.push_back(block.open);
	const size_t second = two ? (size_t)Columns::Balance(heights) : blocks.size();

	// Where each row starts down its column, and every height at which a row of
	// either column starts or ends. The box's rows are cut at all of them, so a
	// row of one column lies across whole rows of the box whatever the heights
	// in the other, and both scroll as one.
	std::vector<unsigned int> tops(rows.size(), 0);
	std::map<unsigned int, unsigned int> edges;
	unsigned int down[2] = { 0, 0 };
	edges[0] = 0;
	for (size_t at = 0; at < blocks.size(); at++) {
		unsigned int& reached = down[at < second ? 0 : 1];
		for (unsigned int row : blocks[at].lines) {
			tops[row] = reached;
			reached += rows[row].height;
			edges[reached] = 0;
		}
	}
	unsigned int above = 0;
	for (std::map<unsigned int, unsigned int>::iterator edge = edges.begin();
			edge != edges.end(); ++edge) {
		if (edge->first > above)
			box->AddRow(edge->first - above);
		edge->second = box->GetRowCount();
		above = edge->first;
	}

	for (size_t at = 0; at < blocks.size(); at++) {
		const unsigned int x = at < second ? 0 : columnWidth + SETTINGS_COLUMN_GAP;
		for (unsigned int index : blocks[at].lines) {
			Row& row = rows[index];
			row.boxRow = edges[tops[index]];
			row.boxRows = edges[tops[index] + row.height] - row.boxRow;
			row.line->SetBaseX(x);
			row.line->SetBaseY(tops[index]);
			row.line->Resize(columnWidth, row.height);
			box->AddAcross(row.boxRow, row.boxRows, row.line);
		}
	}

	// A heading that was just folded or unfolded holds its place, so the section
	// opens beneath the bar rather than the panel moving out from under it.
	// Otherwise the focused setting, and only if there is one: a resize would
	// otherwise throw the view back to the top.
	int position = -1;
	if (scrollToRow >= 0) {
		for (unsigned int i = 0; i < shown.size() && position < 0; i++) {
			if ((int)shown[i] == scrollToRow)
				position = (int)i;
		}
		scrollToRow = -1;
	}
	if (position < 0)
		position = FocusPosition();
	if (position < 0)
		return;
	// An appearance that has just been opened is brought into view with what it
	// opened, as far as that fits.
	for (size_t i = shown.size(); i-- > (size_t)position + 1;) {
		if (rows[shown[i]].under == (int)shown[position]) {
			BringIntoView(rows[shown[i]]);
			break;
		}
	}
	BringIntoView(rows[shown[position]]);
}

// The whole of a row, which beside another column can lie across several rows
// of the box.
void SettingsPanel::BringIntoView(const Row& row) {
	box->ScrollRowIntoView(row.boxRow + row.boxRows - 1);
	box->ScrollRowIntoView(row.boxRow);
}

// Whether the setting a row stands for is switched on, for the benefit of the
// settings that depend on it. Anything that is not a switch counts as on: a
// colour is not the kind of thing that gates other settings.
bool SettingsPanel::SettingIsOn(const Row& row) {
	const Settings::Descriptor* setting = About(row);
	if (!setting)
		return true;
	switch (setting->kind) {
		case Settings::KindBool:
			return setting->boolValue ? *setting->boolValue : true;
		case Settings::KindToggle:
			return setting->toggleValue ? setting->toggleValue->state : true;
		// A slider is a switch too where it carries one, so a setting can hang off
		// a rail being in force the same way it hangs off a checkbox.
		case Settings::KindSlider:
			return setting->boolValue ? *setting->boolValue : true;
		default:
			return true;
	}
}

// A heading goes on naming its section, and folding it, whatever has switched
// off the switch it carries.
void SettingsPanel::SetRowEnabled(Row& row, bool enabled) {
	if (row.label && !row.heading) row.label->SetEnabled(enabled);
	if (row.nameSwitch) row.nameSwitch->SetEnabled(enabled);
	if (row.control) row.control->SetEnabled(enabled);
	if (row.hotkey) row.hotkey->SetEnabled(enabled);
	for (unsigned int line = 0; line < row.noteLines.size(); line++)
		row.noteLines[line]->SetEnabled(enabled);
}

// One pass in registration order, so a setting under a setting that is itself
// under a third is off when either above it is. A parent registered after its own
// child is not found, and the child is left alone rather than guessed at.
void SettingsPanel::ApplyDependencies() {
	for (unsigned int i = 0; i < rows.size(); i++) {
		Row& row = rows[i];
		row.enabled = true;

		const Settings::Descriptor* setting = About(row);
		if (setting && setting->parent.length() > 0) {
			std::map<std::string, unsigned int>::iterator found =
				byKey.find(setting->parent);
			if (found != byKey.end() && found->second < i) {
				Row& above = rows[found->second];
				row.enabled = above.enabled && SettingIsOn(above);
			}
		}

		SetRowEnabled(row, row.enabled);
	}
}

// Whether the cursor is over a hook, whether or not that hook is taking input.
// Hook::InRange answers no for anything disabled, which is the wrong question
// here: a setting greyed out because its parent is off is precisely the one whose
// help someone is reaching for. Never through a window drawn over this one: the
// help would be for a setting that cannot be seen.
static bool Over(Hook* hook) {
	if (!hook || !hook->IsActive())
		return false;
	unsigned int x = (*p_D2CLIENT_MouseX), y = (*p_D2CLIENT_MouseY);
	return UI::InPos(x, y, hook->GetX(), hook->GetY(), hook->GetXSize(),
		hook->GetYSize()) && !hook->IsCoveredAt(x, y);
}

Hook* SettingsPanel::NamedHook(const Row& row) {
	if (row.nameSwitch)
		return row.nameSwitch;
	return row.label ? (Hook*)row.label : row.control;
}

// The three hooks a name can be drawn by, given the colours to draw it in. They
// share no base class that knows about text colour, so which of them a row has is
// decided from its kind, the same way it was built.
static void ColorName(Hook* named, Settings::Kind kind, TextColor resting,
		TextColor hover, TextColor off) {
	switch (kind) {
		case Settings::KindBool:
		case Settings::KindToggle: {
			Checkhook* check = (Checkhook*)named;
			check->SetTextColor(resting);
			check->SetHoverColor(hover);
			check->SetDisabledColor(off);
			break;
		}

		case Settings::KindColor: {
			Colorhook* color = (Colorhook*)named;
			color->SetTextColor(resting);
			color->SetHoverColor(hover);
			color->SetDisabledColor(off);
			break;
		}

		// Everything else is named by a Texthook: a label beside a control, or a
		// heading.
		default: {
			Texthook* text = (Texthook*)named;
			text->SetColor(resting);
			text->SetHoverColor(hover);
			text->SetDisabledColor(off);
			break;
		}
	}
}

void SettingsPanel::ApplyFocusColors() {
	for (unsigned int i = 0; i < rows.size(); i++) {
		Row& row = rows[i];
		// The band behind the row the keyboard is on, a heading included: the
		// same band a list draws behind its selected row.
		row.line->SetSurface(((int)i == focusRow && HasFocus()) ? Tokens::Fill::Band : -1);
		if (!row.heading && (!row.setting || row.setting->kind == Settings::KindNote))
			continue;
		Hook* named = NamedHook(row);
		if (!named)
			continue;

		// A heading is not a value to change, but it does fold, and the whole bar
		// is what folds it: it lifts under the mouse anywhere along the row rather
		// than only over its text, which is as far as a Texthook would know to
		// look. Its own hover colour is therefore settled here rather than left to
		// the hook.
		bool heading = row.heading;
		TextColor resting = SETTINGS_LABEL_COLOR;
		TextColor hover = SETTINGS_LABEL_HOVER;
		if (heading) {
			resting = (row.bar && Over(row.bar)) ?
				Tokens::Text::HeadingHover : Tokens::Text::Heading;
			hover = resting;
		} else if (row.bar) {
			// An appearance opens from anywhere along its row, as a heading does.
			resting = hover = Over(row.bar) ? SETTINGS_LABEL_HOVER : SETTINGS_LABEL_COLOR;
		}
		TextColor off = Tokens::Text::Disabled;

		if ((int)i == focusRow && HasFocus()) {
			resting = hover = SETTINGS_FOCUS_COLOR;
			off = SETTINGS_FOCUS_DISABLED;
		}

		// A row named by its switch is named by a Checkhook, whatever kind of
		// setting it is, so it is coloured the way an on/off row is. One with a
		// label is named by that, as a heading is and a setting with a control
		// beside its name, whatever names the setting on its own page.
		Settings::Kind namedAs = row.nameSwitch ? Settings::KindBool :
			(row.label ? Settings::KindKey : row.setting->kind);
		ColorName(named, namedAs, resting, hover, off);
	}
}

bool SettingsPanel::HasHelp(unsigned int row) {
	const Settings::Descriptor* setting = About(rows[row]);
	return setting && (!setting->help.empty() || !SharedText(row).empty());
}

// Follows the mouse over the setting's name, which is the target the cursor is
// already on, or anywhere along a row that opens what is under it, which is one
// target from end to end. A binding that shares its key says so under the mouse
// as well, where the mark is. A key that moves onto a row describes that row
// instead, until the mouse next moves, so the help is there for the keyboard
// too. Rebuilt only when the row changes, as a row is in hand for many frames.
void SettingsPanel::UpdateHelp() {
	const unsigned int mouseX = *p_D2CLIENT_MouseX, mouseY = *p_D2CLIENT_MouseY;
	if (focusRow != helpFocusRow) {
		helpByKey = focusRow >= 0;
		helpFocusRow = focusRow;
	}
	if (mouseX != helpMouseX || mouseY != helpMouseY) {
		helpByKey = false;
		helpMouseX = mouseX;
		helpMouseY = mouseY;
	}

	int over = -1;
	if (IsActive() && helpByKey) {
		if (FocusPosition() >= 0 && HasHelp((unsigned int)focusRow))
			over = focusRow;
	} else if (IsActive()) {
		for (unsigned int position = 0; position < shown.size() && over < 0; position++) {
			Row& row = rows[shown[position]];
			if (!HasHelp(shown[position]))
				continue;
			const bool also = !SharedText(shown[position]).empty();
			if (Over(Opens(row) ? (Hook*)row.line : NamedHook(row)) ||
					(also && Over(row.hotkey)))
				over = (int)shown[position];
		}
	}

	if (over < 0) {
		helpTip->SetActive(false);
		shownHelp = -1;
		return;
	}

	if (over != shownHelp) {
		// The help alone: the row it is under names the setting already, and
		// repeating that name in the panel made a two line tip of a one line one.
		// Then what else is on its key, as something to read first.
		std::vector<TooltipLine> lines;
		const std::string also = SharedText((unsigned int)over);
		if (!About(rows[over])->help.empty())
			lines.push_back(TooltipLine(About(rows[over])->help, Tokens::Text::Muted));
		if (!also.empty())
			lines.push_back(TooltipLine(also, Tokens::Text::Body));
		helpTip->SetLines(lines);
		shownHelp = over;
	}

	// Over the whole row rather than the name the cursor happens to be on, so the
	// tip lands in the same place whatever kind of row it describes. Must follow
	// SetLines(): where it fits depends on how big it turned out.
	Flexhook* line = rows[over].line;
	helpTip->SetMaxWidth(line->GetXSize());
	helpTip->PlaceAbove(line->GetX(), line->GetY(), line->GetXSize(), line->GetYSize());
	helpTip->SetActive(true);
}

// A number box holds text; the setting behind it is a number. Nothing else knows
// how to get from one to the other, so this does, in one place rather than in
// every module that owns a number.
void SettingsPanel::SyncNumbers() {
	for (unsigned int i = 0; i < rows.size(); i++) {
		Row& row = rows[i];
		if (!row.setting || row.setting->kind != Settings::KindNumber)
			continue;
		Inputhook* input = (Inputhook*)row.control;
		if (!input || !row.setting->intValue)
			continue;

		std::string text = input->GetText();
		if (input->IsFocused()) {
			// Typed into, so the box leads and the setting follows. Anything that
			// is not a number reads as nothing typed yet rather than as zero.
			if (text.length() > 0) {
				unsigned int typed = (unsigned int)strtoul(text.c_str(), NULL, 10);
				if (row.setting->numberMax > 0 && typed > row.setting->numberMax)
					typed = row.setting->numberMax;
				*row.setting->intValue = typed;
			}
			continue;
		}

		// Not being typed into, so the setting leads: it may have been changed by a
		// reload or by something else entirely.
		char expected[16];
		sprintf_s(expected, sizeof(expected), "%u", *row.setting->intValue);
		if (text.compare(expected) != 0)
			input->SetText("%s", expected);
	}
}

// A text box holds the setting itself, so there is nothing to convert - only the
// length limit to keep, which the box knows nothing about.
void SettingsPanel::SyncText() {
	for (unsigned int i = 0; i < rows.size(); i++) {
		Row& row = rows[i];
		if (!row.setting || row.setting->kind != Settings::KindText)
			continue;
		Inputhook* input = (Inputhook*)row.control;
		if (!input || !row.setting->textValue)
			continue;

		std::string text = input->GetText();
		if (input->IsFocused()) {
			// Typed into, so the box leads. Cut to the limit as it is typed rather
			// than when it is saved, so what is on screen is what the setting holds.
			unsigned int max = row.setting->textMax;
			if (max > 0 && text.length() > max) {
				text = text.substr(0, max);
				input->SetText("%s", text.c_str());
			}
			if (text.compare(*row.setting->textValue) != 0)
				*row.setting->textValue = text;
			continue;
		}

		// Not being typed into, so the setting leads: it may have been reverted or
		// read again from the file.
		if (text.compare(*row.setting->textValue) != 0)
			input->SetText("%s", row.setting->textValue->c_str());
	}
}

// The caret does not outlive the window being closed: a box left focused would
// still have it when the window came back, in front of someone who had not clicked
// into anything.
void SettingsPanel::ClearInputFocus() {
	for (unsigned int i = 0; i < rows.size(); i++) {
		Row& row = rows[i];
		if (!row.setting)
			continue;
		if (row.setting->kind != Settings::KindNumber &&
				row.setting->kind != Settings::KindText)
			continue;
		Inputhook* input = (Inputhook*)row.control;
		if (input)
			input->SetFocused(false);
	}
}

// Both kinds of box, since either can have the caret.
bool SettingsPanel::InputFocused() {
	for (unsigned int i = 0; i < rows.size(); i++) {
		Row& row = rows[i];
		if (!row.setting)
			continue;
		if (row.setting->kind != Settings::KindNumber &&
				row.setting->kind != Settings::KindText)
			continue;
		Inputhook* input = (Inputhook*)row.control;
		if (input && input->IsActive() && input->IsFocused())
			return true;
	}
	return false;
}

// A set's box holds which options are ticked, and the setting a line of text.
// Whichever has changed since the two were last in step leads: the setting after
// a revert or a reload, the box after a click in its list.
void SettingsPanel::SyncSets() {
	for (unsigned int i = 0; i < rows.size(); i++) {
		Row& row = rows[i];
		if (!row.setting || row.setting->kind != Settings::KindSet)
			continue;
		MultiCombohook* box = (MultiCombohook*)row.control;
		if (!box || !row.setting->textValue)
			continue;

		std::string& text = *row.setting->textValue;
		if (!row.setShown || text.compare(row.setText) != 0) {
			row.setChosen = Settings::Set::Chosen(text, row.setting->setValues);
			box->SetChosen(row.setChosen);
			row.setShown = true;
		} else {
			const std::vector<unsigned int> chosen = box->GetChosen();
			if (chosen == row.setChosen)
				continue;
			row.setChosen = chosen;
			text = Settings::Set::Choose(text, chosen, row.setting->setValues);
		}
		row.setText = text;
	}
}

void SettingsPanel::Search(const std::string& text) {
	const bool searching = !query.empty();
	query = ToLower(Trim(text));
	words = Settings::Search::Words(query);
	if (!searching && !query.empty())
		rail->ClearSelection();
	box->SetScrollRow(0);
	ApplyFilter();
}

void SettingsPanel::OnDraw() {
	if (builtVersion != Settings::Version())
		Build();
	MarkSharedKeys();
	FollowChooser();
	FollowRail();
	chosen = (unsigned int)(std::max)(0, PageIndex(page));

	narrow = !RailFits();
	side->SetActive(!narrow);
	top->SetActive(narrow);

	// A style whose text has changed size is a row that has changed height.
	for (const Row& row : rows) {
		if (!row.sample)
			continue;
		const unsigned int was = row.sample->GetYSize();
		row.sample->Measure();
		if (row.sample->GetYSize() != was)
			needsLayout = true;
	}

	// The box is told how big it is before its rows are laid in it.
	root->Resize(tab->GetXSize(), tab->GetYSize());
	root->LayOut();
	if (needsLayout || box->GetXSize() != laidOutWidth ||
			box->GetYSize() != laidOutHeight)
		Relayout();

	ApplyDependencies();
	ApplyFocusColors();
	SyncNumbers();
	SyncText();
	SyncSets();
	UpdateHelp();
}

// Where the focused setting currently sits on screen, or -1 if it is filtered out
// or there is nothing focused. Rows on screen and rows in the panel are not the
// same list, and this is the only place that knows how to get from one to the
// other.
int SettingsPanel::FocusPosition() {
	if (focusRow < 0)
		return -1;
	for (unsigned int i = 0; i < shown.size(); i++) {
		if ((int)shown[i] == focusRow)
			return (int)i;
	}
	return -1;
}

// Headings and notes are stepped over rather than landed on: there is nothing to
// be done to them, so stopping there would read as the key having failed.
void SettingsPanel::SetFocusPosition(int position) {
	if (shown.empty()) {
		focusRow = -1;
		return;
	}
	if (position < 0)
		position = 0;
	if (position >= (int)shown.size())
		position = (int)shown.size() - 1;

	int at = position;
	while (at < (int)shown.size() && !IsFocusable(rows[shown[at]]))
		at++;
	if (at >= (int)shown.size()) {
		// Nothing focusable below it, so look back up instead.
		at = position;
		while (at >= 0 && !IsFocusable(rows[shown[at]]))
			at--;
	}
	if (at < 0)
		return;

	focusRow = (int)shown[at];
	BringIntoView(rows[focusRow]);
}

int SettingsPanel::FirstPositionInView() {
	for (unsigned int i = 0; i < shown.size(); i++) {
		if (rows[shown[i]].boxRow >= box->GetFirstVisibleRow())
			return (int)i;
	}
	return 0;
}

void SettingsPanel::MoveFocus(int delta) {
	int position = FocusPosition();
	// Nothing focused yet, so the first press lands on something the user can
	// already see rather than back at the top of the panel.
	if (position < 0) {
		SetFocusPosition(FirstPositionInView());
		return;
	}

	// Headings and notes are stepped over rather than counted as travel, so a
	// press always moves by a whole setting.
	int at = position;
	int steps = (delta < 0) ? -delta : delta;
	int direction = (delta < 0) ? -1 : 1;
	for (int taken = 0; taken < steps; taken++) {
		int next = at + direction;
		while (next >= 0 && next < (int)shown.size() &&
				!IsFocusable(rows[shown[next]]))
			next += direction;
		if (next < 0 || next >= (int)shown.size())
			break;
		at = next;
	}
	SetFocusPosition(at);
}

// Space and enter do whatever the focused row's control does, for the kinds where
// that means anything. A colour or a hotkey opens a picker of its own, which is a
// gesture rather than a value to step through.
//
// A heading folds. One that switches its section does both: the space bar is the
// switch, as it is on a tick, and enter still folds.
void SettingsPanel::ActuateFocused(BYTE key) {
	if (focusRow < 0 || focusRow >= (int)rows.size() || FocusPosition() < 0)
		return;

	if (rows[focusRow].sample ||
			(rows[focusRow].heading && !(rows[focusRow].master && key == VK_SPACE))) {
		ToggleRow((unsigned int)focusRow);
		return;
	}

	// Only a setting whose parent is on: a greyed out setting does nothing when
	// clicked, so it should do nothing here either. Nor does a row of the
	// Hotkeys page, which shows the setting's key and not its value.
	if (!rows[focusRow].enabled || rows[focusRow].mirrorOf >= 0)
		return;

	const Settings::Descriptor* setting = About(rows[focusRow]);
	if (!setting)
		return;

	switch (setting->kind) {
		case Settings::KindBool:
			if (setting->boolValue)
				*setting->boolValue = !*setting->boolValue;
			break;
		case Settings::KindToggle:
			if (setting->toggleValue)
				setting->toggleValue->state = !setting->toggleValue->state;
			break;
		case Settings::KindEnum:
			if (setting->intValue && !setting->options.empty() && rows[focusRow].control) {
				Combohook* combo = (Combohook*)rows[focusRow].control;
				combo->SetSelectedIndex((combo->GetSelectedIndex() + 1) %
					(unsigned int)setting->options.size());
			}
			break;
		// The rail is stepped by the arrow keys, so what is left for space and
		// enter is the switch - and a slider without one has nothing to do here.
		case Settings::KindSlider:
			if (setting->boolValue && rows[focusRow].control)
				((Sliderhook*)rows[focusRow].control)->Flip();
			break;
		// The button is pressed, so the window opens as it does for a click, and
		// a set's list opens and shuts.
		case Settings::KindLink:
		case Settings::KindSet:
			if (rows[focusRow].control)
				rows[focusRow].control->OnFocusKey(false, VK_RETURN);
			break;
		default:
			break;
	}
}

bool SettingsPanel::OnKey(bool up, BYTE key) {
	// A box being typed into owns the keys that move the caret. The panel gets
	// first refusal on every key, so without this, home and end would jump the list
	// while someone was part way through editing a name.
	if (InputFocused())
		return false;

	// A set's open list takes the keys that walk it and tick its options.
	if (focusRow >= 0 && rows[focusRow].setting && rows[focusRow].control &&
			rows[focusRow].setting->kind == Settings::KindSet &&
			Overlays::IsOpen((MultiCombohook*)rows[focusRow].control) &&
			(key == VK_UP || key == VK_DOWN || key == VK_SPACE || key == VK_RETURN))
		return rows[focusRow].control->OnFocusKey(up, key);

	// Ctrl with Tab turns to the next page, and with Shift as well to the one
	// before, as it walks the tabs of a window that has them.
	if (key == VK_TAB && ((GetKeyState(VK_LCONTROL) & 0x80) || (GetKeyState(VK_RCONTROL) & 0x80))) {
		if (!up && !pages.empty()) {
			bool back = (GetKeyState(VK_LSHIFT) & 0x80) || (GetKeyState(VK_RSHIFT) & 0x80);
			int count = (int)pages.size();
			TurnTo(((PageIndex(page) + (back ? -1 : 1)) % count + count) % count);
		}
		return true;
	}

	switch (key) {
		case VK_UP:
		case VK_DOWN:
		case VK_PRIOR:
		case VK_NEXT:
		case VK_HOME:
		case VK_END: {
			if (up)
				return true;
			// A boxful less one row, so the row being read stays on screen.
			int visible = (int)box->GetVisibleRowCount();
			int step = (visible > 1) ? (visible - 1) : 1;
			switch (key) {
				case VK_UP:		MoveFocus(-1); break;
				case VK_DOWN:	MoveFocus(1); break;
				case VK_PRIOR:	MoveFocus(-step); break;
				case VK_NEXT:	MoveFocus(step); break;
				case VK_HOME:	SetFocusPosition(0); break;
				case VK_END:	SetFocusPosition((int)shown.size() - 1); break;
			}
			return true;
		}

		// Folding from the keyboard, as the sets panel does it. Left on a setting
		// goes out to its heading and shuts it, so there is always a way back out
		// of a section without reaching for the mouse.
		//
		// A slider takes these keys for itself: nudging the value is what left and
		// right mean on a rail, and it is the only way to set one without the
		// mouse. The way out of its section is still left on the heading above it,
		// or home.
		case VK_LEFT:
		case VK_RIGHT: {
			if (focusRow < 0)
				return false;

			// Only while there is a value to move: a slider its parent has switched
			// off, or one its own switch has, does nothing when dragged, so the
			// keys go back to folding the section rather than being swallowed by a
			// control that is inert.
			Sliderhook* slider = (rows[focusRow].setting &&
				rows[focusRow].setting->kind == Settings::KindSlider) ?
					(Sliderhook*)rows[focusRow].control : NULL;
			if (slider && rows[focusRow].enabled && slider->IsOn() &&
					FocusPosition() >= 0) {
				if (!up)
					slider->Step((key == VK_LEFT) ? -1 : 1);
				return true;
			}

			if (!FoldingActive())
				return false;
			if (up)
				return true;

			// An appearance and what is under it answer as a heading and its
			// section do, and the row nearest above is the one gone out to.
			Row& row = rows[focusRow];
			const bool opens = Opens(row);

			if (key == VK_LEFT) {
				if (opens) {
					if (IsShut(row))
						return true;		// already shut, and nowhere further out
					ToggleRow((unsigned int)focusRow);
				} else {
					// Out to the row above rather than being let go of, so folding
					// and unfolding are both reachable from where the key left it.
					const int above = row.under >= 0 ? row.under : row.headingRow;
					if (above >= 0) {
						focusRow = above;
						ToggleRow((unsigned int)above);
					}
				}
			} else if (opens) {
				if (IsShut(row))
					ToggleRow((unsigned int)focusRow);
				else
					MoveFocus(1);			// open already, so step into it
			}
			return true;
		}

		case VK_SPACE:
		case VK_RETURN:
			if (focusRow < 0)
				return false;
			if (!up)
				ActuateFocused(key);
			return true;
	}
	return false;
}

void SettingsPanel::OnClose() {
	ClearInputFocus();
	helpTip->SetActive(false);
	shownHelp = -1;
	helpByKey = false;
	focusRow = -1;
	helpFocusRow = -1;
	opened.clear();
	Search("");
}
