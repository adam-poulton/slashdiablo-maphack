#include "MarkerPanel.h"
#include <algorithm>
#include <set>
#include "FieldPairs.h"
#include "ForgeFile.h"
#include "../Settings/SettingsRegistry.h"
#include "../../BH.h"
#include "../../D2Ptrs.h"
#include "../../Drawing/Atoms/Boxhook/Boxhook.h"
#include "../../Drawing/Atoms/Texthook/Texthook.h"
#include "../../Drawing/Layout/Foldhook.h"
#include "../../Drawing/Molecules/Buttonhook/Buttonhook.h"
#include "../../Drawing/Organisms/Colorhook/Colorhook.h"
#include "../../Drawing/Molecules/Combohook/Combohook.h"
#include "../../Drawing/Molecules/Inputhook/Inputhook.h"
#include "../../Drawing/Molecules/Noticehook.h"
#include "../../Drawing/Molecules/Sectionhook.h"
#include "../../Drawing/Molecules/Tooltiphook/Tooltiphook.h"
#include "../../Drawing/Organisms/Popups.h"

using namespace Drawing;

// The list's rows reach this far out past the tab's margin, so the band behind
// the one in hand does not sit against what is drawn on it, as every list's
// does. What is over and under the list keeps to the margin.
#define MM_ROW_INSET		2

// The list's share of the tab, whatever its rows come to be called: a name is
// typed a letter at a time, and a list that widened with it would move the editor
// it is typed in. A longer name is cut short in its row. The least holds the tabs
// and the buttons of the Items tab over and under its list.
#define MM_LIST_PERCENT		28
#define MM_LIST_LEAST		220
#define MM_LIST_MOST		320

// The buttons under the list, clear of its last row and of the foot of the tab.
#define MM_BUTTONS_GAP		Tokens::Space::S
#define MM_BUTTONS_FOOT		Tokens::Space::XXS
#define MM_BUTTON_HEIGHT	Tokens::Size::Control
#define MM_BUTTON_GAP		Tokens::Space::S

// Between how a marker is drawn and what it matches, and the lines the longest
// of what one covers is broken into at the narrowest.
#define MM_SECTION_GAP		Tokens::Space::M
#define MM_COVERS_LINES		2

// Between what a menu was opened by and the menu under it.
#define MM_MENU_DROP		2

// Either side of the line between the list and the editor.
#define MM_DIVIDER_GAP		Tokens::Space::M

// A list setting under the editor, as wide as the settings window draws one.
#define MM_ATTACHED_WIDTH	120

// The tip over a name, in the colour the settings window's are drawn in.
#define MM_TIP_WIDTH		240
#define MM_TIP_COLOR		Tokens::Text::Muted

#define MM_LABEL_COLOR		Tokens::Text::Label

static_assert(SECTION_TEXT_TOP == MAP_ICON_ROW_TEXT_TOP,
	"a heading's text is as far down its row as the rows' under it");

MarkerPanel::MarkerPanel(UI* ui, std::string name, Settings::Section section) :
		UIPanel(name, ui), section(section), builtVersion(0), frame(NULL), bannerRow(NULL),
		banner(NULL), root(NULL), listColumn(NULL), listHead(NULL), listFoot(NULL),
		listButtons(NULL), detail(NULL),
		markerForm(NULL), looks(NULL), moreLooks(NULL), attachedRows(NULL),
		tip(NULL), shownTip(-1), confirm(NULL), menu(NULL),
		labelWidth(0), detailMinWidth(0), minWidth(0), minHeight(0), rowsGiven(0),
		wasFront(true), list(NULL) {
	typedef Flexhook::Rule Rule;

	frame = new Flexhook(tab, Flexhook::Column);
	frame->SetPadding(UI_CONTENT_MARGIN - MM_ROW_INSET, MM_TOP, UI_CONTENT_MARGIN, MM_BOTTOM);
	frame->SetAlign(Flex::AlignStretch);
	bannerRow = frame->Add(new Flexhook(frame->GetContent(), Flexhook::Column));
	bannerRow->SetPadding(MM_ROW_INSET, 0, 0, MM_TOP);
	bannerRow->SetAlign(Flex::AlignStretch);
	banner = bannerRow->Add(new Bannerhook(bannerRow->GetContent(), 0, 0, "", Bannerhook::Danger));
	bannerRow->SetActive(false);

	root = frame->Add(new Flexhook(frame->GetContent(), Flexhook::Row), Rule::Grow());
	root->SetAlign(Flex::AlignStretch);
	listColumn = root->Add(new Flexhook(root->GetContent(), Flexhook::Column),
		Rule::Fixed(MM_LIST_LEAST));
	listHead = listColumn->Add(new Flexhook(listColumn->GetContent(), Flexhook::Column));
	listHead->SetPadding(MM_ROW_INSET, 0, 0, 0);
	list = listColumn->Add(new MarkerListhook(listColumn->GetContent(), 0, 0), Rule::Grow());
	listFoot = listColumn->Add(new Flexhook(listColumn->GetContent(), Flexhook::Column));
	listFoot->SetPadding(MM_ROW_INSET, 0, 0, 0);
	root->AddSpace(MM_DIVIDER_GAP);
	root->AddDivider();
	root->AddSpace(MM_DIVIDER_GAP);
	detail = root->Add(new Flexhook(root->GetContent(), Flexhook::Column), Rule::Grow());

	markerForm = detail->Add(new Flexhook(detail->GetContent(), Flexhook::Column));
	Flexhook* look = AddSection(markerForm, "Look", &lookFold);
	looks = look->Add(new Flexhook(look->GetContent(), Flexhook::Column));
	moreLooks = look->Add(new Flexhook(look->GetContent(), Flexhook::Column));
	markerForm->AddSpace(MM_SECTION_GAP);
	Flexhook* matches = AddSection(markerForm, "Matches", &matchFold);
	AddPassage(covers, matches);
	attachedRows = matches->Add(new Flexhook(matches->GetContent(), Flexhook::Column));

	// Placed and switched on by UpdateTip().
	tip = new Tooltiphook(InGame, 0, 0);
	tip->SetActive(false);

	confirm = new Dialoghook(ui->GetVisibility());
	menu = new Menuhook(ui->GetVisibility());
}

MarkerPanel::~MarkerPanel() {
	delete tip;
	delete confirm;
	delete menu;
}

void MarkerPanel::AskToDelete(const std::string& title, const std::string& question,
		std::function<void()> confirmed) {
	HideTip();
	confirm->Ask(title, question, "Delete", true, confirmed);
}

void MarkerPanel::OpenRowMenu(unsigned int x, unsigned int y, const std::vector<MenuItem>& items,
		std::function<void(unsigned int)> picked) {
	HideTip();
	menu->Open(x, y, items, picked);
}

void MarkerPanel::CloseRowMenu() {
	if (menu->IsOpen())
		menu->Close();
}

void MarkerPanel::OpenMenuBy(Hook* opener, const std::vector<MenuItem>& items,
		std::function<void(unsigned int)> picked) {
	HideTip();
	menu->OpenBy(opener, MM_MENU_DROP, items, picked);
}

Buttonhook* MarkerPanel::AddListButton(const char* label, std::function<void()> clicked) {
	if (!listButtons) {
		listButtons = listFoot->Add(new Flexhook(listFoot->GetContent(), Flexhook::Row));
		listButtons->SetGap(MM_BUTTON_GAP);
		listButtons->SetPadding(0, MM_BUTTONS_GAP, 0, MM_BUTTONS_FOOT);
	}
	Buttonhook* button = listButtons->Add(new Buttonhook(listButtons->GetContent(), 0, 0,
		MM_BUTTON_HEIGHT, std::string(label)));
	button->SetOnClick(clicked);
	return button;
}

void MarkerPanel::PushListButtonsApart() {
	if (listButtons)
		listButtons->AddSpace(0, 1);
}

Flexhook* MarkerPanel::AddPlainRow(Flexhook* column) {
	Flexhook* line = column->Add(new Flexhook(column->GetContent(), Flexhook::Row),
		Flexhook::Rule::Fixed(MAP_ICON_ROW_HEIGHT));
	line->SetTextLine(MAP_ICON_ROW_TEXT_TOP);
	return line;
}

Texthook* MarkerPanel::StartWithLabel(Flexhook* line, const char* label) {
	FormRow row;
	row.line = line;
	row.label = line->Add(new Texthook(line->GetContent(), 0, 0, "%s", label),
		Flexhook::Rule::Fixed((int)labelWidth));
	row.label->SetColor(MM_LABEL_COLOR);
	formRows.push_back(row);
	return row.label;
}

Flexhook* MarkerPanel::AddFormRow(Flexhook* column, const char* label, Texthook** made) {
	Flexhook* line = AddPlainRow(column);
	Texthook* name = StartWithLabel(line, label);
	if (made)
		*made = name;
	return line;
}

// Padded under what is in it to the height of the other rows while that is one
// line tall.
Flexhook* MarkerPanel::AddTallRow(Flexhook* column, const char* label) {
	Flexhook* line = column->Add(new Flexhook(column->GetContent(), Flexhook::Row));
	line->SetTextLine(MAP_ICON_ROW_TEXT_TOP);
	line->SetPadding(0, 0, 0, MAP_ICON_ROW_TEXT_TOP);
	StartWithLabel(line, label);
	return line;
}

Flexhook* MarkerPanel::AddPairRow(Flexhook* column) {
	Flexhook* pair = column->Add(new Flexhook(column->GetContent(), Flexhook::Row));
	FieldPairs::MakePair(pair, MAP_ICON_ROW_HEIGHT);
	return pair;
}

Flexhook* MarkerPanel::AddField(Flexhook* pair, const char* label, Texthook** made) {
	Flexhook* field = pair->Add(new Flexhook(pair->GetContent(), Flexhook::Row),
		Flexhook::Rule::Grow().Aligned(Flex::AlignStart));
	field->SetTextLine(MAP_ICON_ROW_TEXT_TOP);
	if (!label)
		return field;
	Texthook* name = StartWithLabel(field, label);
	if (made)
		*made = name;
	return field;
}

Flexhook* MarkerPanel::AddSection(Flexhook* column, const char* text, Fold* fold) {
	column->Add(new Sectionhook(column->GetContent(), text, fold));
	return column->Add(new Foldhook(column->GetContent(), fold));
}

// Only a setting that can be off says anything about whether the marker is drawn.
void MarkerPanel::FindParent(Marker& marker, const std::string& parentKey) {
	marker.parentBool = NULL;
	marker.parentToggle = NULL;
	if (parentKey.empty())
		return;
	for (const Settings::Descriptor& setting : Settings::All()) {
		if (setting.key.compare(parentKey) != 0)
			continue;
		if (setting.kind == Settings::KindToggle)
			marker.parentToggle = setting.toggleValue;
		else if (setting.kind == Settings::KindBool)
			marker.parentBool = setting.boolValue;
		marker.parentLabel = setting.label;
		return;
	}
}

void MarkerPanel::EnsureMarkers() {
	if (builtVersion == Settings::Version())
		return;
	builtVersion = Settings::Version();

	std::set<std::string> built;
	for (const Marker& marker : markers) {
		built.insert(marker.key);
		for (const Attached& attached : marker.attached)
			built.insert(attached.key);
	}

	std::vector<const Settings::Descriptor*> settings =
		Settings::In(section);

	for (const Settings::Descriptor* setting : settings) {
		if (setting->kind != Settings::KindMapIcon || !setting->styleValue)
			continue;
		if (built.count(setting->key))
			continue;
		built.insert(setting->key);

		Marker marker;
		marker.key = setting->key;
		marker.label = setting->label;
		marker.style = setting->styleValue;
		marker.options = setting->styleOptions;
		marker.editor = looks->Add(new MapIconhook(looks->GetContent(), 0, 0,
			setting->styleValue, setting->styleOptions));
		marker.help = setting->help;
		FindParent(marker, setting->parent);
		markers.push_back(marker);
	}

	// What hangs off a marker, built once whichever marker it is on.
	for (const Settings::Descriptor* setting : settings) {
		if (setting->kind != Settings::KindEnum || !setting->intValue)
			continue;
		if (built.count(setting->key))
			continue;
		for (Marker& marker : markers) {
			if (marker.key.compare(setting->parent) != 0)
				continue;
			built.insert(setting->key);
			Attached attached;
			attached.key = setting->key;
			attached.line = AddFormRow(attachedRows, setting->label.c_str());
			attached.control = attached.line->Add(new Combohook(attached.line->GetContent(),
				0, 0, MM_ATTACHED_WIDTH, setting->intValue, setting->options),
				Flexhook::Rule::Fixed(MM_ATTACHED_WIDTH));
			marker.attached.push_back(attached);
			break;
		}
	}

	PushRows();
	Measure();
}

// The markers as the list shows them, under their caption where the tab has one,
// and whatever a derived panel lists after them. Given every frame, since a row
// shows its marker as it is styled now, but for a tab with no markers whose own
// rows have not changed since they were given.
void MarkerPanel::PushRows() {
	const unsigned int revision = RowsRevision();
	if (revision == 0 || revision != rowsGiven || !markers.empty()) {
		std::vector<MarkerListRow> rows;
		std::string caption = MarkersCaption();
		if (!caption.empty() && !markers.empty())
			rows.push_back(MarkerListRow::Caption(caption));
		for (unsigned int i = 0; i < markers.size(); i++)
			rows.push_back(MarkerListRow::Marker((int)i, markers[i].label, *markers[i].style,
				markers[i].help));
		AppendRows(rows);
		list->SetRows(rows);
		rowsGiven = revision;
	}
	if (list->GetSelected() < 0 && KeepsPick())
		list->SelectFirst();
}

// Everything here measures text, so it is worked out once per set of markers
// rather than every frame.
void MarkerPanel::Measure() {
	labelWidth = 0;
	for (const Marker& marker : markers)
		labelWidth = (std::max)(labelWidth, marker.editor->GetNaturalLabelWidth());
	for (const FormRow& row : formRows)
		labelWidth = (std::max)(labelWidth,
			row.label->GetNaturalXSize() + MAP_ICON_LABEL_GAP);

	unsigned int detailHeight = 0, listMinHeight = list->GetNaturalYSize();
	detailMinWidth = 0;
	MeasureExtra(labelWidth, detailMinWidth, detailHeight, listMinHeight);

	for (Marker& marker : markers) {
		marker.editor->SetLabelWidth(labelWidth);
		detailMinWidth = (std::max)(detailMinWidth, marker.editor->GetMinXSize());
		for (const Attached& attached : marker.attached)
			detailMinWidth = (std::max)(detailMinWidth,
				labelWidth + attached.control->GetXSize());
		detailHeight = (std::max)(detailHeight,
			marker.editor->GetHeightFor(marker.editor->GetMinXSize()) +
			moreLooks->GetHeightFor(marker.editor->GetMinXSize()) + MM_SECTION_GAP +
			(2 + MM_COVERS_LINES + (unsigned int)marker.attached.size()) * MAP_ICON_ROW_HEIGHT);
	}

	for (const FormRow& row : formRows)
		row.line->SetRule(row.label, Flexhook::Rule::Fixed((int)labelWidth));

	unsigned int detailX = UI_CONTENT_MARGIN - MM_ROW_INSET + MM_LIST_LEAST +
		MM_DIVIDER_GAP + DIVIDER_WIDTH + MM_DIVIDER_GAP;
	minWidth = !HasRows() ? 0 : detailX + detailMinWidth + UI_CONTENT_MARGIN;

	unsigned int tallest = (std::max)(listHead->GetNaturalYSize() + listMinHeight +
		listFoot->GetNaturalYSize(), detailHeight);
	minHeight = !HasRows() ? 0 : MM_TOP + tallest + MM_BOTTOM;
}

// The list down the left, the line beside it, and the editor of the marker in
// hand with what is attached to it under it. Every other marker's controls are
// put away, so only one marker's are ever answering the mouse and only its
// rows take room in the column.
void MarkerPanel::Layout() {
	frame->SetActive(HasRows());

	root->SetRule(listColumn, Flexhook::Rule::Fixed(Columns::Side((int)tab->GetXSize(),
		MM_LIST_PERCENT, MM_LIST_LEAST, MM_LIST_MOST)));

	int selected = list->GetSelected();
	markerForm->SetActive(selected >= 0 && selected < (int)markers.size());
	for (unsigned int i = 0; i < markers.size(); i++) {
		bool editing = ((int)i == selected);
		markers[i].editor->SetActive(editing);
		for (Attached& attached : markers[i].attached)
			attached.line->SetActive(editing);
	}

	frame->Resize(tab->GetXSize(), tab->GetYSize());
	if (markerForm->IsShown()) {
		LayOutNow();
		FillPassage(covers, markers[selected].help);
	}
	if (HasRows())
		ShowExtra(selected);
}

void MarkerPanel::AddPassage(Passage& passage, Flexhook* column) {
	passage.column = column->Add(new Flexhook(column->GetContent(), Flexhook::Column));
}

void MarkerPanel::FillPassage(Passage& passage, const std::string& text) {
	const unsigned int width = passage.column->GetXSize();
	if (text == passage.text && width == passage.width)
		return;
	passage.text = text;
	passage.width = width;
	const std::vector<std::string> lines = Texthook::Wrap(text, width, Tokens::Type::Body);
	while (passage.lines.size() < lines.size()) {
		Flexhook* row = AddPlainRow(passage.column);
		passage.lines.push_back(row->Add(new Texthook(row->GetContent(), 0, 0, "")));
		passage.lines.back()->SetColor(MM_LABEL_COLOR);
		passage.rows.push_back(row);
	}
	for (size_t i = 0; i < passage.lines.size(); i++) {
		passage.rows[i]->SetActive(i < lines.size());
		passage.lines[i]->SetText("%s", i < lines.size() ? lines[i].c_str() : "");
	}
}

// Each file's problem a sentence of its own, said the way the chat says it as
// the window closes.
void MarkerPanel::UpdateBanner() {
	std::string said;
	for (ForgeFile* file : { BH::forge, BH::itemForge }) {
		const std::string& problem = file->GetProblem();
		if (!problem.empty())
			said += (said.empty() ? "" : " ") + problem + ", so your changes are not saved.";
	}
	banner->SetText(said);
	bannerRow->SetActive(!said.empty());
}

unsigned int MarkerPanel::GetMinHeight() {
	if (minHeight == 0 || !bannerRow->IsActive())
		return minHeight;
	return minHeight + bannerRow->GetYSize();
}

// Over the row the pointer is on, rebuilt only when that changes: the pointer
// rests on one row for many frames. Not while a picker or a dropdown is open,
// which the tip would be drawn over, nor through a window drawn over this one,
// nor while a row's name is being typed.
void MarkerPanel::UpdateTip() {
	int over = -1;
	if (IsActive() && !Overlays::AnyTransient() && !OverlayOpen() && !list->IsRenaming())
		over = list->GetHoveredRow();
	const MarkerListRow* row = over < 0 ? NULL : list->GetRow((unsigned int)over);
	unsigned int x = 0, y = 0, width = 0, height = 0;
	if (!row || row->help.empty() || !list->GetRowBox((unsigned int)over, x, y, width, height)) {
		HideTip();
		return;
	}

	if (over != shownTip) {
		std::vector<TooltipLine> lines;
		lines.push_back(TooltipLine(row->help, MM_TIP_COLOR));
		tip->SetMaxWidth(MM_TIP_WIDTH);
		tip->SetLines(lines);
		shownTip = over;
	}
	// After SetLines(): where it fits depends on how big it turned out.
	tip->PlaceAbove(x, y, width, height);
	tip->SetActive(true);
}

void MarkerPanel::HideTip() {
	tip->SetActive(false);
	shownTip = -1;
}

// The tip is drawn with the screen rather than the window, so it has to be put
// away as the window goes.
void MarkerPanel::OnClose() {
	HideTip();
	confirm->Close();
	CloseRowMenu();
}

// Up and down the list, as through the settings window's rows, and left and
// right out of and into its groups. With Ctrl, up and down move the row picked
// instead, where it is one that can be. The space bar switches it on and off, and
// Delete asks to remove it. An open colour picker or dropdown belongs
// to the marker in hand, so the keys are left alone while one is up rather than
// moving to another marker from under it, and a box being typed in keeps the
// keys it does not use itself.
bool MarkerPanel::OnKey(bool up, BYTE key) {
	if (!HasRows() || Overlays::AnyTransient() || Inputhook::current || OverlayOpen())
		return false;
	switch (key) {
		case VK_UP:
		case VK_DOWN:
		case VK_HOME:
		case VK_END:
		case VK_LEFT:
		case VK_RIGHT:
			if (up)
				return true;
			switch (key) {
				case VK_UP:
				case VK_DOWN: {
					const int step = key == VK_UP ? -1 : 1;
					if (GetKeyState(VK_CONTROL) & 0x8000)
						list->MovePicked(step);
					else
						list->MoveSelection(step);
					break;
				}
				case VK_HOME:	list->SelectFirst(); break;
				case VK_END:	list->SelectLast(); break;
				case VK_LEFT:	list->StepOut(); break;
				case VK_RIGHT:	list->StepIn(); break;
			}
			return true;
		case VK_SPACE:	return !up && list->SwitchPicked();
		case VK_DELETE:	return !up && list->RemovePicked();
	}
	return false;
}

std::string MarkerPanel::ParentOffStatus() const {
	if (markers.empty())
		return std::string();
	const Marker& marker = markers[0];
	bool off = (marker.parentToggle && !marker.parentToggle->state) ||
		(marker.parentBool && !*marker.parentBool);
	if (!off)
		return std::string();
	return "Not drawn while " + marker.parentLabel + " is off";
}

// Why the marker in hand is not on the map whatever it is set to. A derived
// panel's rows hang off what the markers hang off.
std::string MarkerPanel::GetStatus() {
	int selected = list->GetSelected();
	if (selected < 0)
		return std::string();
	if (selected >= (int)markers.size())
		return ParentOffStatus();
	const Marker& marker = markers[selected];
	bool off = (marker.parentToggle && !marker.parentToggle->state) ||
		(marker.parentBool && !*marker.parentBool);
	if (!off)
		return std::string();
	return "Not drawn while " + marker.parentLabel + " is off";
}

void MarkerPanel::OnDraw() {
	EnsureMarkers();
	Sync();
	PushRows();
	UpdateBanner();
	// Only the tab in front is seen, so only it is laid out: and once more as it
	// goes to the back, which is when what it has open over it is put away.
	const bool front = IsActive();
	if (front || wasFront)
		Layout();
	wasFront = front;
	UpdateTip();
}
