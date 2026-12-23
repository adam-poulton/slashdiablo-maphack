#ifdef BH_AGENT

#include "GalleryPanels.h"
#include <algorithm>
#include <vector>
#include "../Forge/TokenCompletions.h"
#include "../Tracking/HudStyle.h"
#include "../../Drawing/Layout/Foldhook.h"
#include "../../Drawing/Molecules/Buttonhook/Buttonhook.h"
#include "../../Drawing/Molecules/Sectionhook.h"
#include "../../Drawing/Molecules/Tabhook/Tabhook.h"
#include "../../Drawing/Molecules/Togglehook/Togglehook.h"
#include "../../Drawing/Organisms/MapIconhook/MapIconhook.h"
#include "../../Drawing/Atoms/Texthook/TextMetrics.h"

using namespace Drawing;

namespace {
	// The controls' grid: a column of names, two columns of each control
	// switched on, two of it switched off.
	const unsigned int kNameX = UI_CONTENT_MARGIN;
	const unsigned int kOnX = 130;
	const unsigned int kOnX2 = 260;
	const unsigned int kOffX = 400;
	const unsigned int kOffX2 = 530;
	const unsigned int kHeadY = Tokens::Space::XS;
	const unsigned int kFirstRowY = 22;
	const unsigned int kRowHeight = Tokens::Size::RowForm;
	const unsigned int kRowTextTop = 6;		// a row's top to its line of text
	const unsigned int kRowCount = 17;

	// The last row carries an icon, and is as much taller than the rest as a
	// box carrying one is, with a pixel clear above and below it.
	const unsigned int kIconRowExtra = Tokens::Size::ControlIcon + 2 - Tokens::Size::RowForm;

	const unsigned int kBoxWidth = 120;		// a text box, a dropdown, a slider
	const unsigned int kNarrowWidth = 28;	// a dropdown of one character
	const unsigned int kIconButton = 14;
	const unsigned int kIconButtonGap = Tokens::Space::M;

	// The lists' tab.
	const unsigned int kListTop = Tokens::Space::XS;
	const unsigned int kListGap = Tokens::Space::L;
	const unsigned int kGroupedShare = 60;	// percent of the tab's width
	const unsigned int kGroupedRows = 9;	// fewer than it holds, so it scrolls
	const unsigned int kTickedPadding = Tokens::Space::S;
	const unsigned int kCarriedPadding = Tokens::Space::XS;
	const unsigned int kCarriedRows = 6;	// as many as there are between the two
	const int kSelectedRow = 8;
	const int kFoldedHeading = 0;
	const int kFoldedGroup = 4;
	const int kPickedRule = 8;
	const unsigned int kListsMinWidth = 400;
	const unsigned int kListsMinHeight = 240;	// the Forge's list under the ticked one, as folded

	// The tokens' tab: three columns, each under a heading.
	const unsigned int kFillsX = UI_CONTENT_MARGIN;
	const unsigned int kTextX = 220;
	const unsigned int kMeasuresX = 400;
	const unsigned int kSectionY = Tokens::Space::XS;
	const unsigned int kSectionFirstY = 22;
	const unsigned int kSwatchWidth = 24;
	const unsigned int kSwatchHeight = 12;
	const unsigned int kSwatchPitch = 18;
	const unsigned int kSwatchNameColumn = 80;	// a fill's name to its number
	const unsigned int kRolePitch = 14;
	const unsigned int kBarLabelX = 48;
	const unsigned int kBarGap = Tokens::Space::S;
	const unsigned int kTokensMinWidth = 560;
	const unsigned int kTokensMinHeight = 270;

	// The layout tab.
	const int kLayoutLabel = 80;		// the column the rows' labels share
	const int kLayoutBoxMin = 100;		// the least a box that grows is drawn at
	const int kLayoutPaneMin = 120;
	const int kLayoutFieldMin = 340;	// the least a field of a pair is drawn at
	const int kLayoutSplitMin = 80;		// the least the list and its details are tall
	const int kMoreEmptyHeight = 44;	// the card an empty panel's words stand in

	// The table's tab.
	const unsigned int kTableRows = 24;			// more than fit, so it scrolls
	const unsigned int kTableNameLeast = 80;
	const unsigned int kTableWordsLeast = 110;	// the least a column of words wraps in
	const unsigned int kTableCutLeast = 70;		// narrower than what is in it
	const int kTableMinHeight = 120;

	Texthook* Line(HookGroup* group, unsigned int x, unsigned int y, TextColor color,
			const std::string& text) {
		Texthook* line = new Texthook(group, x, y, "%s", text.c_str());
		line->SetColor(color);
		return line;
	}

	Boxhook* Block(HookGroup* group, unsigned int x, unsigned int y, unsigned int width,
			unsigned int height, int fill) {
		Boxhook* block = new Boxhook(group, x, y, width, height);
		block->SetColor(fill);
		block->SetTransparency(BTNormal);
		return block;
	}
}

bool* GalleryControlsPanel::Flag(bool value) {
	flags[flagCount] = value;
	return &flags[flagCount++];
}

unsigned int* GalleryControlsPanel::Number(unsigned int value) {
	numbers[numberCount] = value;
	return &numbers[numberCount++];
}

void GalleryControlsPanel::Put(Hook* hook, unsigned int x, unsigned int row, unsigned int inset) {
	hook->SetBaseX(x);
	hook->SetBaseY(kFirstRowY + row * kRowHeight + kRowTextTop - inset);
}

void GalleryControlsPanel::Put(Hook* hook, unsigned int x, unsigned int row) {
	Put(hook, x, row, hook->GetTextInset());
}

void GalleryControlsPanel::Caption(unsigned int row, const char* text) {
	Put(Line(tab, 0, 0, Tokens::Text::Label, text), kNameX, row);
}

GalleryControlsPanel::GalleryControlsPanel(UI* ui) : UIPanel("Controls", ui),
		flagCount(0), numberCount(0), iconRow(0), iconsBuilt(false) {
	Line(tab, kOnX, kHeadY, Tokens::Text::Muted, "Enabled");
	Line(tab, kOffX, kHeadY, Tokens::Text::Muted, "Disabled");

	unsigned int row = 0;

	Caption(row, "Button");
	for (bool enabled : { true, false }) {
		Buttonhook* button = new Buttonhook(tab, 0, 0, Tokens::Size::ControlTall, std::string("Apply"));
		button->SetEnabled(enabled);
		Put(button, enabled ? kOnX : kOffX, row, (Tokens::Size::ControlTall - BodyTextHeight) / 2);
	}

	// Each mark at rest, then the filter held down as it is while its rows show.
	Caption(++row, "Icon button");
	const unsigned int iconInset = (kIconButton - BodyTextHeight) / 2;
	for (bool enabled : { true, false }) {
		const unsigned int x = enabled ? kOnX : kOffX;
		Buttonhook* filter = new Buttonhook(tab, 0, 0, kIconButton, Icons::Filter);
		Buttonhook* close = new Buttonhook(tab, 0, 0, kIconButton, Icons::Close);
		filter->SetEnabled(enabled);
		close->SetEnabled(enabled);
		Put(filter, x, row, iconInset);
		Put(close, x + kIconButton + kIconButtonGap, row, iconInset);
	}
	Buttonhook* held = new Buttonhook(tab, 0, 0, kIconButton, Icons::Filter);
	held->SetPressed(true);
	Put(held, kOnX2, row, iconInset);

	Caption(++row, "Check box");
	for (bool enabled : { true, false }) {
		Checkhook* off = new Checkhook(tab, 0, 0, Flag(false), "Off");
		Checkhook* on = new Checkhook(tab, 0, 0, Flag(true), "On");
		off->SetEnabled(enabled);
		on->SetEnabled(enabled);
		Put(off, enabled ? kOnX : kOffX, row);
		Put(on, enabled ? kOnX2 : kOffX2, row);
	}

	Caption(++row, "Switch");
	for (bool enabled : { true, false }) {
		Togglehook* off = new Togglehook(tab, 0, 0, Flag(false));
		Togglehook* on = new Togglehook(tab, 0, 0, Flag(true));
		off->SetEnabled(enabled);
		on->SetEnabled(enabled);
		Put(off, enabled ? kOnX : kOffX, row);
		Put(on, enabled ? kOnX2 : kOffX2, row);
	}

	Caption(++row, "Link");
	for (bool enabled : { true, false }) {
		Texthook* link = Line(tab, 0, 0, Tokens::Text::Action, "Add rule");
		link->SetHoverColor(Tokens::Text::ActionHover);
		link->SetEnabled(enabled);
		Put(link, enabled ? kOnX : kOffX, row);
	}

	// As it sits on a row beside other controls: empty, then holding something.
	Caption(++row, "Text box");
	Inputhook* empty = new Inputhook(tab, 0, 0, kBoxWidth, "");
	empty->SetCompact(true);
	empty->SetPlaceholder("Search");
	Put(empty, kOnX, row);
	for (bool enabled : { true, false }) {
		Inputhook* filled = new Inputhook(tab, 0, 0, kBoxWidth, "Shako");
		filled->SetCompact(true);
		filled->SetEnabled(enabled);
		Put(filled, enabled ? kOnX2 : kOffX, row);
	}

	Caption(++row, "Text box, alone");
	for (bool enabled : { true, false }) {
		Inputhook* box = new Inputhook(tab, 0, 0, kBoxWidth, "");
		box->SetPlaceholder("Search");
		box->SetEnabled(enabled);
		Put(box, enabled ? kOnX : kOffX, row);
	}

	// Offering what a token being typed could be, as a Forge label does: type a
	// percent sign in it.
	Caption(++row, "Token box");
	Inputhook* written = new Inputhook(tab, 0, 0, kBoxWidth, "%%GOLD%%%%NAME%% ");
	written->SetCompact(true);
	Put(TokenCompletions::OfferTokens(written, LabelTokens::InLabel), kOnX, row);

	Caption(++row, "Dropdown");
	const std::vector<std::string> difficulties = { "Normal", "Nightmare", "Hell" };
	for (bool enabled : { true, false }) {
		Combohook* combo = new Combohook(tab, 0, 0, kBoxWidth, Number(1), difficulties);
		combo->SetEnabled(enabled);
		Put(combo, enabled ? kOnX : kOffX, row);
	}
	Combohook* narrow = new Combohook(tab, 0, 0, kNarrowWidth, Number(0),
		std::vector<std::string>({ "<", "=", ">" }));
	narrow->SetArrow(false);
	Put(narrow, kOnX2, row);

	// With nothing chosen, with more chosen than the box has room to name and a
	// search box over its list, and with what is chosen said by name.
	Caption(++row, "Multiselect");
	const std::vector<std::string> bases = { "Amulet", "Belt", "Boots", "Circlet", "Gloves", "Helm",
		"Ring", "Shield" };
	const std::vector<unsigned int> picked[] = { {}, { 0, 2, 4, 6 }, { 2, 4 } };
	const unsigned int multiX[] = { kOnX, kOnX2, kOffX };
	for (unsigned int each = 0; each < 3; each++) {
		MultiCombohook* multi = new MultiCombohook(tab, 0, 0, kBoxWidth, bases, "Any base type");
		multi->SetMaxVisible(6);
		if (multiX[each] == kOnX2)
			multi->SetSearchable();
		multi->SetChosen(picked[each]);
		multi->SetEnabled(multiX[each] != kOffX);
		Put(multi, multiX[each], row);
	}

	// Options that are colours, each in its own. Black, which could not be read,
	// is in the usual one.
	Caption(++row, "Color dropdown");
	for (bool enabled : { true, false }) {
		Combohook* combo = new Combohook(tab, 0, 0, kBoxWidth, Number(Gold), HudStyle::ColorNames());
		combo->SetOptionColors(HudStyle::OptionColors());
		combo->SetEnabled(enabled);
		Put(combo, enabled ? kOnX : kOffX, row);
	}
	Combohook* dark = new Combohook(tab, 0, 0, kBoxWidth, Number(Black), HudStyle::ColorNames());
	dark->SetOptionColors(HudStyle::OptionColors());
	Put(dark, kOnX2, row);

	Caption(++row, "Key binding");
	for (bool enabled : { true, false }) {
		Keyhook* bound = new Keyhook(tab, 0, 0, Number('K'), "");
		bound->SetEnabled(enabled);
		Put(bound, enabled ? kOnX : kOffX, row);
	}
	Put(new Keyhook(tab, 0, 0, Number(0), ""), kOnX2, row);

	// Bound to a key something else has too.
	Caption(++row, "Shared key");
	Keyhook* also = new Keyhook(tab, 0, 0, Number('K'), "");
	also->SetShared(true);
	Put(also, kOnX, row);

	// On, then with the switch a row gives it turned off, then disabled.
	Caption(++row, "Slider");
	for (bool enabled : { true, false }) {
		Sliderhook* slider = new Sliderhook(tab, 0, 0, kBoxWidth, Number(40), 0, 100, 5, "%");
		slider->SetEnabled(enabled);
		Put(slider, enabled ? kOnX : kOffX, row);
	}
	Sliderhook* switchedOff = new Sliderhook(tab, 0, 0, kBoxWidth, Number(40), 0, 100, 5, "%");
	switchedOff->SetSwitch(Flag(false));
	Put(switchedOff, kOnX2, row);

	// On, then disabled, then with an opacity, whose picker has a slider for it.
	Caption(++row, "Color");
	for (bool enabled : { true, false }) {
		Colorhook* color = new Colorhook(tab, 0, 0, Number(Tokens::Fill::Success), "Fill color");
		color->SetEnabled(enabled);
		Put(color, enabled ? kOnX : kOffX, row);
	}
	Colorhook* faded = new Colorhook(tab, 0, 0, Number(Tokens::Fill::Success), "Faded");
	faded->SetOpacity(Number(40), Opacity::Smooth);
	Put(faded, kOnX2, row);

	Caption(++row, "Tabs");
	const std::vector<std::string> sections = { "Rules", "Tiers", "Names" };
	for (bool enabled : { true, false }) {
		Tabhook* tabs = new Tabhook(tab, 0, 0, sections);
		tabs->SetSelected(1);
		tabs->SetEnabled(enabled);
		Put(tabs, enabled ? kOnX : kOffX, row);
	}

	iconRow = ++row;
}

// The game's chest sprite and the shapes, in a box that carries an icon. The
// row's line of text is as far down its extra height as it is up it.
void GalleryControlsPanel::BuildIconRow() {
	iconsBuilt = true;
	const unsigned int iconLine = kFirstRowY + iconRow * kRowHeight + kRowTextTop + kIconRowExtra / 2;
	Line(tab, kNameX, iconLine, Tokens::Text::Label, "Icon dropdown");
	std::vector<MapIcon::Icon> icons;
	for (int icon = 0; icon < MapIcon::IconCount; icon++)
		icons.push_back((MapIcon::Icon)icon);
	for (bool enabled : { true, false }) {
		MapIconStyle& style = iconStyles[enabled ? 0 : 1];
		style.icon = MapIcon::Cross;
		style.size = 4;
		style.fillColor = MapIcon::NoColor;
		style.borderColor = Tokens::Fill::Danger;
		MapIconCombohook* combo = new MapIconCombohook(tab, 0, 0, &style, icons);
		combo->SetEnabled(enabled);
		combo->SetBaseX(enabled ? kOnX : kOffX);
		combo->SetBaseY(iconLine - combo->GetTextInset());
	}
}

void GalleryControlsPanel::OnDraw() {
	if (!iconsBuilt)
		BuildIconRow();
}

unsigned int GalleryControlsPanel::GetMinWidth() {
	return kOffX2 + kBoxWidth + UI_CONTENT_MARGIN;
}

unsigned int GalleryControlsPanel::GetMinHeight() {
	return kFirstRowY + kRowCount * kRowHeight + kIconRowExtra + Tokens::Space::S;
}

GalleryListsPanel::GalleryListsPanel(UI* ui) : UIPanel("Lists", ui),
		orderedNames({ "Andariel", "Duriel", "Mephisto", "Diablo" }),
		looseNames({ "Baal", "Nihlathak" }), namesChanged(true), filled(false),
		laidOutWidth(0), laidOutHeight(0) {
	// Nothing is measured here: the columns and the rows wait for the first
	// draw, which is on the thread allowed to ask the game how wide text is.
	grouped = new Listhook(tab, 0, 0, 0, 0);
	ticked = new Listhook(tab, 0, 0, 0, 0);
	nested = new MarkerListhook(tab, 0, 0);

	ordered = new Listhook(tab, 0, 0, 0, 0);
	loose = new Listhook(tab, 0, 0, 0, 0);
	for (Listhook* list : { ordered, loose }) {
		const bool from = list == ordered;
		list->SetRowPadding(kCarriedPadding);
		list->SetDrops(from ? Listhook::DropsInOrder : Listhook::DropsAnywhere);
		list->SetDropsTo({ from ? loose : ordered });
		list->SetOnRowDropped([this, from](const ListDrop& drop) {
			Carry(from, drop.row, drop.to == ordered, drop.at);
		});
		list->SetRowAction(from ? Icons::Close : Icons::Plus, [this, from](int row) {
			Carry(from, row, !from, (unsigned int)orderedNames.size());
		});
	}
}

void GalleryListsPanel::Carry(bool fromOrdered, int row, bool toOrdered, unsigned int at) {
	std::vector<std::string>& from = fromOrdered ? orderedNames : looseNames;
	std::vector<std::string>& to = toOrdered ? orderedNames : looseNames;
	if (row < 0 || (size_t)row >= from.size())
		return;
	const std::string name = from[row];
	from.erase(from.begin() + row);
	to.insert(toOrdered && at < to.size() ? to.begin() + at : to.end(), name);
	namesChanged = true;
}

void GalleryListsPanel::Fill() {
	std::vector<ListColumn> columns;
	columns.push_back(ListColumn("Name", 0, 3, 0, Tokens::Text::Action, Tokens::Text::Selected));
	columns.push_back(ListColumn("Area", 0, 2, Tokens::Space::M, Tokens::Text::Muted));
	grouped->SetColumns(columns);
	const ListColumn name("", 0, 1, 0, Tokens::Text::Action, Tokens::Text::Selected);
	ordered->SetColumns({ name });
	loose->SetColumns({ name });

	std::vector<ListRow> rows;
	rows.push_back(ListRow({ "Act 1" }, true));
	rows.push_back(ListRow({ "Bishibosh", "Cold Plains" }));
	rows.push_back(ListRow({ "Rakanishu", "Stony Field" }));
	rows.push_back(ListRow({ "Griswold", "Tristram" }));
	rows.push_back(ListRow({ "Treehead Woodfist", "Dark Wood" }));
	rows.push_back(ListRow({ "The Countess", "Forgotten Tower" }));
	rows.push_back(ListRow({ "Act 2" }, true));
	rows.push_back(ListRow({ "Radament", "Sewers" }));
	rows.push_back(ListRow({ "Creeping Feature", "Stony Tomb" }));
	rows.push_back(ListRow({ "Beetleburst", "Far Oasis" }));
	rows.push_back(ListRow({ "Coldworm the Burrower", "Maggot Lair" }));
	rows.push_back(ListRow({ "The Summoner", "Arcane Sanctuary" }));
	rows.push_back(ListRow({ "Act 3" }, true));
	rows.push_back(ListRow({ "Sszark the Burning", "Spider Cavern" }));
	rows.push_back(ListRow({ "Witch Doctor Endugu", "Flayer Dungeon" }));
	rows.push_back(ListRow({ "Stormtree", "Lower Kurast" }));
	rows.push_back(ListRow({ "Battlemaid Sarina", "Ruined Temple" }));
	rows.push_back(ListRow({ "Icehawk Riftwing", "Sewers" }));
	grouped->SetRows(rows);
	grouped->SetGroupFolded(kFoldedHeading, true);
	grouped->SetSelectedRow(kSelectedRow);

	std::vector<ListColumn> tickColumns;
	tickColumns.push_back(ListColumn("", CHECK_BOX_SIZE + CHECK_LABEL_GAP, 0, 0, Tokens::Text::Body));
	tickColumns.push_back(ListColumn("", 0, 1, 0, Tokens::Text::Action, Tokens::Text::Selected));
	ticked->SetColumns(tickColumns);
	ticked->SetRowPadding(kTickedPadding);

	std::vector<ListRow> ticks;
	const char* const names[] = { "Normal", "Nightmare", "Hell" };
	for (unsigned int i = 0; i < 3; i++) {
		ListRow one({ "", names[i] });
		one.check = (i != 1) ? 1 : 0;
		ticks.push_back(one);
	}
	ticked->SetRows(ticks);

	tree.push_back(MarkerListRow::Group(0, "Uniques").Switched(true).Movable().Removable());
	tree.push_back(MarkerListRow::Group(1, "Jewellery").Switched(true).Under(1).Movable().Removable());
	tree.push_back(MarkerListRow::Plain(2, "Stone of Jordan").Switched(true).Locked(true).Under(2)
		.Movable().Removable());
	tree.push_back(MarkerListRow::Plain(3, "Mara's Kaleidoscope").Switched(false).Under(2).Movable().Removable());
	tree.push_back(MarkerListRow::Group(kFoldedGroup, "Charms").Switched(true).Under(1).Movable().Removable());
	tree.push_back(MarkerListRow::Plain(5, "Annihilus").Switched(true).Under(2).Movable().Removable());
	tree.push_back(MarkerListRow::Plain(6, "Gheed's Fortune").Switched(true).Under(2).Movable().Removable());
	tree.push_back(MarkerListRow::Group(7, "Runes").Switched(false).Movable().Removable());
	tree.push_back(MarkerListRow::Plain(kPickedRule, "High runes").Switched(true, true).Under(1).Movable().Removable());
	nested->SetRows(tree);
	nested->SetFolded(kFoldedGroup, true);
	nested->SetSelected(kPickedRule);
}

void GalleryListsPanel::OnDraw() {
	if (!IsActive())
		return;
	if (!filled) {
		Fill();
		filled = true;
	}
	MarkerListMove move;
	if (nested->TakeMove(move)) {
		const auto row = tree.begin() + move.row, before = tree.begin() + move.before;
		auto end = row + 1;
		while (row->group && end != tree.end() && end->depth > row->depth)
			++end;
		if (before > row)
			std::rotate(row, end, before);
		else
			std::rotate(before, row, end);
		nested->SetRows(tree);
		nested->SetSelected(move.id);
	}
	int id;
	if (nested->TakeRemove(id)) {
		const auto row = std::find_if(tree.begin(), tree.end(),
			[id](const MarkerListRow& each) { return each.id == id; });
		auto end = row;
		while (end != tree.end() && (end == row || end->depth > row->depth))
			++end;
		tree.erase(row, end);
		nested->SetRows(tree);
	}
	if (namesChanged) {
		namesChanged = false;
		for (Listhook* list : { ordered, loose }) {
			std::vector<std::vector<std::string>> rows;
			for (const std::string& name : list == ordered ? orderedNames : looseNames)
				rows.push_back({ name });
			list->SetRows(rows);
		}
	}

	const unsigned int width = tab->GetXSize(), height = tab->GetYSize();
	if (width == laidOutWidth && height == laidOutHeight)
		return;
	laidOutWidth = width;
	laidOutHeight = height;

	const unsigned int room = width > 2 * UI_CONTENT_MARGIN + kListGap ?
		width - 2 * UI_CONTENT_MARGIN - kListGap : 0;
	const unsigned int groupedWidth = room * kGroupedShare / 100;

	grouped->SetBaseX(UI_CONTENT_MARGIN);
	grouped->SetBaseY(kListTop);
	grouped->SetSize(groupedWidth,
		grouped->GetHeaderHeight() + kGroupedRows * grouped->GetRowHeight());

	const unsigned int carriedY = kListTop + grouped->GetYSize() + kListGap;
	const unsigned int carriedWidth = (groupedWidth - kListGap) / 2;
	ordered->SetBaseX(UI_CONTENT_MARGIN);
	loose->SetBaseX(UI_CONTENT_MARGIN + carriedWidth + kListGap);
	for (Listhook* list : { ordered, loose }) {
		list->SetBaseY(carriedY);
		list->SetSize(carriedWidth, kCarriedRows * list->GetRowHeight());
	}

	ticked->SetBaseX(UI_CONTENT_MARGIN + groupedWidth + kListGap);
	ticked->SetBaseY(kListTop);
	ticked->SetSize(room - groupedWidth, ticked->GetRowCount() * ticked->GetRowHeight());

	const unsigned int nestedY = kListTop + ticked->GetYSize() + kListGap;
	nested->SetBaseX(UI_CONTENT_MARGIN + groupedWidth + kListGap);
	nested->SetBaseY(nestedY);
	nested->SetSize(room - groupedWidth, height > nestedY ? height - nestedY : 0);
}

unsigned int GalleryListsPanel::GetMinWidth() {
	return kListsMinWidth;
}

unsigned int GalleryListsPanel::GetMinHeight() {
	return kListsMinHeight;
}

void GalleryTokensPanel::Heading(unsigned int x, unsigned int y, const char* text) {
	Line(tab, x, y, Tokens::Text::Muted, text);
}

// Edged in the edge's grey, so that a fill as dark as the panel is still seen
// to be there.
void GalleryTokensPanel::Swatch(unsigned int x, unsigned int y, const char* name, int fill) {
	Block(tab, x, y, kSwatchWidth, kSwatchHeight, Tokens::Fill::Edge);
	Block(tab, x + 1, y + 1, kSwatchWidth - 2, kSwatchHeight - 2, fill);

	const unsigned int nameX = x + kSwatchWidth + Tokens::Space::S;
	Line(tab, nameX, y + 1, Tokens::Text::Body, name);
	Texthook* number = new Texthook(tab, nameX + kSwatchNameColumn, y + 1, "0x%02X", fill);
	number->SetColor(Tokens::Text::Muted);
}

void GalleryTokensPanel::Role(unsigned int x, unsigned int y, const char* name, TextColor color) {
	Line(tab, x, y, color, name);
}

void GalleryTokensPanel::Bar(unsigned int x, unsigned int y, const char* name, int width,
		int height, int value) {
	Block(tab, x, y, width, height, Tokens::Fill::Edge);
	Texthook* label = new Texthook(tab, x + kBarLabelX, y, "%s  %d", name, value);
	label->SetColor(Tokens::Text::Body);
}

GalleryTokensPanel::GalleryTokensPanel(UI* ui) : UIPanel("Tokens", ui) {
	struct NamedFill { const char* name; int fill; };
	const NamedFill fills[] = {
		{ "Base", Tokens::Fill::Base }, { "Well", Tokens::Fill::Well },
		{ "Band", Tokens::Fill::Band }, { "Rule", Tokens::Fill::Rule },
		{ "Edge", Tokens::Fill::Edge }, { "Lit", Tokens::Fill::Lit },
		{ "Accent", Tokens::Fill::Accent }, { "AccentLit", Tokens::Fill::AccentLit },
		{ "AccentDim", Tokens::Fill::AccentDim }, { "AccentDimLit", Tokens::Fill::AccentDimLit },
		{ "AccentDeep", Tokens::Fill::AccentDeep },
		{ "Danger", Tokens::Fill::Danger }, { "Warning", Tokens::Fill::Warning },
		{ "Success", Tokens::Fill::Success }, { "Selection", Tokens::Fill::Selection },
	};
	Heading(kFillsX, kSectionY, "Fills");
	unsigned int y = kSectionFirstY;
	for (const NamedFill& each : fills) {
		Swatch(kFillsX, y, each.name, each.fill);
		y += kSwatchPitch;
	}

	struct NamedRole { const char* name; TextColor color; };
	const NamedRole roles[] = {
		{ "Body", Tokens::Text::Body }, { "Muted", Tokens::Text::Muted },
		{ "Title", Tokens::Text::Title }, { "TitleHover", Tokens::Text::TitleHover },
		{ "Label", Tokens::Text::Label }, { "Value", Tokens::Text::Value },
		{ "Action", Tokens::Text::Action }, { "ActionHover", Tokens::Text::ActionHover },
		{ "Selected", Tokens::Text::Selected }, { "Heading", Tokens::Text::Heading },
		{ "HeadingHover", Tokens::Text::HeadingHover }, { "Disabled", Tokens::Text::Disabled },
		{ "Danger", Tokens::Text::Danger },
	};
	Heading(kTextX, kSectionY, "Text");
	y = kSectionFirstY;
	for (const NamedRole& each : roles) {
		Role(kTextX, y, each.name, each.color);
		y += kRolePitch;
	}

	y += Tokens::Space::M;
	Heading(kTextX, y, "Type");
	y += kSectionFirstY - kSectionY;
	Line(tab, kTextX, y, Tokens::Text::Body, "Body")->SetFont(Tokens::Type::Body);
	y += kRolePitch;
	Line(tab, kTextX, y, Tokens::Text::Body, "Caption")->SetFont(Tokens::Type::Caption);

	struct NamedStep { const char* name; int size; };
	const NamedStep steps[] = {
		{ "XXS", Tokens::Space::XXS }, { "XS", Tokens::Space::XS }, { "S", Tokens::Space::S },
		{ "M", Tokens::Space::M }, { "L", Tokens::Space::L }, { "XL", Tokens::Space::XL },
	};
	Heading(kMeasuresX, kSectionY, "Space");
	y = kSectionFirstY;
	for (const NamedStep& each : steps) {
		Bar(kMeasuresX, y, each.name, each.size, BodyTextHeight, each.size);
		y += BodyTextHeight + kBarGap;
	}

	const NamedStep sizes[] = {
		{ "ControlTall", Tokens::Size::ControlTall }, { "RowForm", Tokens::Size::RowForm },
		{ "ControlIcon", Tokens::Size::ControlIcon }, { "RowIcon", Tokens::Size::RowIcon },
	};
	y += Tokens::Space::M;
	Heading(kMeasuresX, y, "Size");
	y += kSectionFirstY - kSectionY;
	for (const NamedStep& each : sizes) {
		Bar(kMeasuresX, y, each.name, Tokens::Space::XL, each.size, each.size);
		y += each.size + kBarGap;
	}
}

unsigned int GalleryTokensPanel::GetMinWidth() {
	return kTokensMinWidth;
}

unsigned int GalleryTokensPanel::GetMinHeight() {
	return kTokensMinHeight;
}

GalleryLayoutPanel::GalleryLayoutPanel(UI* ui) : UIPanel("Layout", ui), filled(false),
		difficulty(1), hellOnly(false) {
	typedef Flexhook::Rule Rule;

	root = new Flexhook(tab, Flexhook::Column);
	root->SetPadding(UI_CONTENT_MARGIN, Tokens::Space::XS, UI_CONTENT_MARGIN, Tokens::Space::XS);
	root->SetGap(Tokens::Space::M);

	// A label, a box that takes what is left, and a button at the far end.
	Flexhook* name = root->Add(new Flexhook(root->GetContent(), Flexhook::Row));
	name->SetGap(Tokens::Space::S);
	name->Add(Line(name->GetContent(), 0, 0, Tokens::Text::Label, "Name"), Rule::Fixed(kLayoutLabel));
	Inputhook* box = name->Add(new Inputhook(name->GetContent(), 0, 0, 0, ""),
		Rule::Grow(1, kLayoutBoxMin));
	box->SetCompact(true);
	box->SetPlaceholder("Grows with the window");
	name->Add(new Buttonhook(name->GetContent(), 0, 0, kIconButton, std::string("Save")));

	// Controls at their own widths, then space that pushes a link to the end.
	Flexhook* pick = root->Add(new Flexhook(root->GetContent(), Flexhook::Row));
	pick->SetGap(Tokens::Space::S);
	pick->Add(Line(pick->GetContent(), 0, 0, Tokens::Text::Label, "Difficulty"), Rule::Fixed(kLayoutLabel));
	pick->Add(new Combohook(pick->GetContent(), 0, 0, 0, &difficulty,
		std::vector<std::string>({ "Normal", "Nightmare", "Hell" })));
	pick->Add(new Checkhook(pick->GetContent(), 0, 0, &hellOnly, "Hell only"));
	pick->AddSpace(0, 1);
	Texthook* reset = pick->Add(Line(pick->GetContent(), 0, 0, Tokens::Text::Action, "Reset"));
	reset->SetHoverColor(Tokens::Text::ActionHover);
	reset->SetOnClick([this]() { difficulty = 1; hellOnly = false; });

	// Three things with the room between them shared out.
	Flexhook* spread = root->Add(new Flexhook(root->GetContent(), Flexhook::Row));
	spread->SetJustify(Flex::JustifyBetween);
	for (const char* label : { "One", "Two", "Three" })
		spread->Add(new Buttonhook(spread->GetContent(), 0, 0, kIconButton, std::string(label)));

	// Two fields side by side where the window has room for both, and one
	// under the other where it has not, under a heading that folds them away.
	Flexhook* section = root->Add(new Flexhook(root->GetContent(), Flexhook::Column));
	section->Add(new Sectionhook(section->GetContent(), "Fields", &fieldsFold));
	Foldhook* fields = section->Add(new Foldhook(section->GetContent(), &fieldsFold));
	Flexhook* pair = fields->Add(new Flexhook(fields->GetContent(), Flexhook::Row));
	pair->SetWrap(true, Tokens::Size::RowForm);
	pair->SetGap(Tokens::Space::XL);
	for (const char* label : { "First", "Second" }) {
		Flexhook* field = pair->Add(new Flexhook(pair->GetContent(), Flexhook::Row),
			Rule::Grow(1, kLayoutFieldMin).Aligned(Flex::AlignStart));
		field->SetGap(Tokens::Space::S);
		field->Add(Line(field->GetContent(), 0, 0, Tokens::Text::Label, label), Rule::Fixed(kLayoutLabel));
		Inputhook* value = field->Add(new Inputhook(field->GetContent(), 0, 0, 0, ""),
			Rule::Grow(1, kLayoutBoxMin));
		value->SetCompact(true);
		value->SetPlaceholder("Beside the other in a wider window");
	}

	// A list with two thirds of the width and what it describes with the rest,
	// a rule between them, the row taking whatever height the others leave.
	Flexhook* split = root->Add(new Flexhook(root->GetContent(), Flexhook::Row),
		Rule::Grow(1, kLayoutSplitMin));
	split->SetGap(Tokens::Space::M);
	split->SetAlign(Flex::AlignStretch);
	list = split->Add(new Listhook(split->GetContent(), 0, 0, 0, 0), Rule::Grow(2, kLayoutPaneMin));
	split->Add(Block(split->GetContent(), 0, 0, 1, 1, Tokens::Fill::Rule), Rule::Fixed(1));
	Flexhook* detail = split->Add(new Flexhook(split->GetContent(), Flexhook::Column),
		Rule::Grow(1, kLayoutPaneMin));
	detail->SetGap(Tokens::Space::XS);
	detail->Add(Line(detail->GetContent(), 0, 0, Tokens::Text::Label, "Detail"));
	detail->Add(Line(detail->GetContent(), 0, 0, Tokens::Text::Muted, "A third of the width"));
	detail->Add(Line(detail->GetContent(), 0, 0, Tokens::Text::Muted, "and all of the height"));

	// The actions, at the end of their row.
	Flexhook* actions = root->Add(new Flexhook(root->GetContent(), Flexhook::Row));
	actions->SetGap(Tokens::Space::S);
	actions->SetJustify(Flex::JustifyEnd);
	actions->Add(new Buttonhook(actions->GetContent(), 0, 0, Tokens::Size::ControlTall, std::string("Cancel")));
	Buttonhook* apply = actions->Add(new Buttonhook(actions->GetContent(), 0, 0,
		Tokens::Size::ControlTall, std::string("Apply")));
	apply->SetVariant(Buttonhook::Primary);
}

void GalleryLayoutPanel::OnDraw() {
	if (!IsActive())
		return;
	if (!filled) {
		std::vector<ListColumn> columns;
		columns.push_back(ListColumn("Route", 0, 2, 0, Tokens::Text::Action, Tokens::Text::Selected));
		columns.push_back(ListColumn("Splits", 40, 0, Tokens::Space::M, Tokens::Text::Muted));
		list->SetColumns(columns);
		std::vector<ListRow> rows;
		rows.push_back(ListRow({ "Act bosses", "5" }));
		rows.push_back(ListRow({ "All quests", "27" }));
		rows.push_back(ListRow({ "One act", "3" }));
		list->SetRows(rows);
		filled = true;
	}
	root->Resize(tab->GetXSize(), tab->GetYSize());
}

unsigned int GalleryLayoutPanel::GetMinWidth() {
	return root->GetMinXSize();
}

unsigned int GalleryLayoutPanel::GetMinHeight() {
	return root->GetMinYSize();
}

GalleryMorePanel::GalleryMorePanel(UI* ui) : UIPanel("More", ui), view(1), clock(0),
		wantMenu(false), wantDialog(false), wantToast(false) {
	typedef Flexhook::Rule Rule;

	// On the screen rather than in the window, which they are drawn over.
	menu = new Menuhook(InGame);
	dialog = new Dialoghook(InGame);

	root = new Flexhook(tab, Flexhook::Column);
	root->SetPadding(UI_CONTENT_MARGIN, Tokens::Space::XS, UI_CONTENT_MARGIN, Tokens::Space::XS);
	root->SetGap(Tokens::Space::M);
	HookGroup* in = root->GetContent();

	Flexhook* badges = root->Add(new Flexhook(in, Flexhook::Row));
	badges->SetGap(Tokens::Space::S);
	badges->Add(Line(badges->GetContent(), 0, 0, Tokens::Text::Label, "Badges"), Rule::Fixed(kLayoutLabel));
	badges->Add(new Badgehook(badges->GetContent(), 0, 0, "12"));
	badges->Add(new Badgehook(badges->GetContent(), 0, 0, "new", Badgehook::Accent));
	badges->Add(new Badgehook(badges->GetContent(), 0, 0, "on", Badgehook::Success));
	badges->Add(new Badgehook(badges->GetContent(), 0, 0, "failed", Badgehook::Danger));

	Flexhook* choice = root->Add(new Flexhook(in, Flexhook::Row));
	choice->SetGap(Tokens::Space::S);
	choice->Add(Line(choice->GetContent(), 0, 0, Tokens::Text::Label, "HUD view"), Rule::Fixed(kLayoutLabel));
	choice->Add(new Segmentedhook(choice->GetContent(), 0, 0, &view,
		std::vector<std::string>({ "Line", "Compact", "Full" })));
	choice->AddSpace(Tokens::Space::L);
	choice->Add(new Radiohook(choice->GetContent(), 0, 0, &clock,
		std::vector<std::string>({ "Game time", "Real time" })));
	choice->AddSpace(Tokens::Space::L);
	Progresshook* progress = choice->Add(new Progresshook(choice->GetContent(), 0, 0, 0), Rule::Grow(1, 40));
	progress->SetProgress(2, 5);

	Fieldhook* name = root->Add(new Fieldhook(in, "Name", kLayoutLabel));
	Inputhook* nameBox = name->SetControl(new Inputhook(name->GetControlGroup(), 0, 0, 0, "Act bosses"));
	nameBox->SetCompact(true);
	name->SetHint("What the route is listed as.");

	Fieldhook* level = root->Add(new Fieldhook(in, "Level", kLayoutLabel));
	Inputhook* levelBox = level->SetControl(new Inputhook(level->GetControlGroup(), 0, 0, 0, "140"),
		Rule::Fixed(60));
	levelBox->SetCompact(true);
	level->SetError("A level is from 1 to 99.");

	Fieldhook* line = root->Add(new Fieldhook(in, "Line", kLayoutLabel));
	Inputhook* lineBox = line->SetControl(new Inputhook(line->GetControlGroup(), 0, 0, 0, "%s",
		"ItemDisplay[amu (RARE OR UNI) !ID]: %YELLOW%<<< %ORANGE%Amulet %NAME% %YELLOW%>>> "
		"%BORDER-0A% %MAP-60% %LINE-9B% // a box that wraps grows to show the whole of a long text"));
	lineBox->SetCompact(true);
	lineBox->SetWraps(4);

	Fieldhook* lines = root->Add(new Fieldhook(in, "Lines", kLayoutLabel));
	Inputhook* linesBox = lines->SetControl(new Inputhook(lines->GetControlGroup(), 0, 0, 0, "%s",
		"// a box of lines keeps the breaks in what is pasted\n"
		"ItemDisplay[r33]: %PURPLE%<<< %ORANGE%T1%MAP% %NAME%%PURPLE% >>>\n"
		"\n"
		"ItemDisplay[amu (RARE OR UNI) !ID]: %YELLOW%<<< %ORANGE%Amulet %NAME% %YELLOW%>>> %BORDER-0A%"));
	linesBox->SetCompact(true);
	linesBox->SetWraps(5, 3);
	linesBox->SetKeepsLines(true);

	root->Add(new Paragraphhook(in, 0, 0, "ItemDisplay[!CLASSIC UNI ci3]: %ORANGE%T1%MAP%%LINE-68% %NAME% "
		"is shown whole, however many lines that takes in the width it is given, and the row it is on "
		"is as tall as they come to."));

	root->Add(new Bannerhook(in, 0, 0, "Your changes are kept as you make them, in forge-markers.json."));
	root->Add(new Bannerhook(in, 0, 0,
		"This rule is not used while its group is off.", Bannerhook::Warning));
	root->Add(new Bannerhook(in, 0, 0,
		"forge-markers.json could not be written, so your changes are not saved.", Bannerhook::Danger));

	Flexhook* card = root->Add(new Flexhook(in, Flexhook::Stack), Rule::Fixed(kMoreEmptyHeight));
	card->SetSurface(Tokens::Fill::Raised, Tokens::Fill::Edge);
	card->SetPadding(Tokens::Space::S);
	card->Add(new Emptyhook(card->GetContent(), 0, 0, "No runs yet. Start one and it is timed here."));

	Flexhook* buttons = root->Add(new Flexhook(in, Flexhook::Row));
	buttons->SetGap(Tokens::Space::S);
	Buttonhook* primary = buttons->Add(new Buttonhook(buttons->GetContent(), 0, 0,
		Tokens::Size::ControlTall, std::string("Primary")));
	primary->SetVariant(Buttonhook::Primary);
	buttons->Add(new Buttonhook(buttons->GetContent(), 0, 0, Tokens::Size::ControlTall, std::string("Secondary")));
	Buttonhook* tertiary = buttons->Add(new Buttonhook(buttons->GetContent(), 0, 0,
		Tokens::Size::ControlTall, std::string("Tertiary")));
	tertiary->SetVariant(Buttonhook::Tertiary);
	Buttonhook* danger = buttons->Add(new Buttonhook(buttons->GetContent(), 0, 0,
		Tokens::Size::ControlTall, std::string("Danger")));
	danger->SetVariant(Buttonhook::Danger);
	buttons->AddSpace(0, 1);
	// Each is noted here and done as the panel next draws, which is where text
	// may be measured.
	menuButton = buttons->Add(new Buttonhook(buttons->GetContent(), 0, 0, Tokens::Size::ControlTall,
		std::string("Menu")));
	menuButton->SetOnClick([this]() { wantMenu = true; });
	Buttonhook* ask = buttons->Add(new Buttonhook(buttons->GetContent(), 0, 0, Tokens::Size::ControlTall,
		std::string("Dialog")));
	ask->SetOnClick([this]() { wantDialog = true; });
	Buttonhook* askEither = buttons->Add(new Buttonhook(buttons->GetContent(), 0, 0,
		Tokens::Size::ControlTall, std::string("Save dialog")));
	askEither->SetOnClick([this]() { wantChoice = true; });
	Buttonhook* askList = buttons->Add(new Buttonhook(buttons->GetContent(), 0, 0,
		Tokens::Size::ControlTall, std::string("List dialog")));
	askList->SetOnClick([this]() { wantList = true; });
	Buttonhook* warn = buttons->Add(new Buttonhook(buttons->GetContent(), 0, 0,
		Tokens::Size::ControlTall, std::string("Warning dialog")));
	warn->SetOnClick([this]() { wantWarning = true; });
	Buttonhook* toast = buttons->Add(new Buttonhook(buttons->GetContent(), 0, 0, Tokens::Size::ControlTall,
		std::string("Toast")));
	toast->SetOnClick([this]() { wantToast = true; });
}

GalleryMorePanel::~GalleryMorePanel() {
	delete menu;
	delete dialog;
}

void GalleryMorePanel::OnDraw() {
	if (!IsActive())
		return;
	root->Resize(tab->GetXSize(), tab->GetYSize());

	if (wantMenu) {
		std::vector<MenuItem> items;
		items.push_back(MenuItem("Favourite"));
		items.push_back(MenuItem("Label"));
		items.back().hotkey = "F2";
		items.push_back(MenuItem("Sign in", false));
		std::vector<std::string> realms;
		for (const char* each : { "Useast", "Uswest", "Europe", "Asia" })
			for (const char* kind : { "ladder", "softcore", "hardcore" })
				realms.push_back(std::string(each) + " " + kind);
		items.push_back(MenuItem("Move to realm").Opening(realms, "Search realms", "No realms match",
			[realms](unsigned int picked) { Toasthook::Show("Moved to " + realms[picked]); }));
		items.push_back(MenuItem("Forget", true, true));
		menu->OpenBy(menuButton, 0, items,
			[](unsigned int picked) { Toasthook::Show(picked == 4 ? "Forgotten" : "Picked"); });
	}
	if (wantDialog)
		dialog->Ask("Delete route", "Delete Act bosses? This cannot be undone.", "Delete", true,
			[]() { Toasthook::Show("Route deleted"); });
	if (wantToast)
		Toasthook::Show("Settings saved");
	if (wantChoice)
		dialog->AskEither("Unsaved changes", "Save what you have changed before closing?",
			"Save changes", "Discard", []() { Toasthook::Show("Saved"); },
			[]() { Toasthook::Show("Discarded"); });
	if (wantWarning)
		dialog->Warn("Hide all items", "Nothing on the ground will be shown.", "Hide anyway",
			[]() { Toasthook::Show("Hidden"); });
	if (wantList)
		dialog->AskEither("This hides valuable items", "Items you can see now will stop showing:\n\n"
			"\tEvery rune, including Zod Rune and Cham Rune\n"
			"\tEvery TC87 unique, including Tyrael's Might and Crown of Ages\n\n"
			"Hidden by the rule \"Junk\".",
			"Go to rule", "Save anyway", []() { Toasthook::Show("Gone to"); },
			[]() { Toasthook::Show("Saved"); });
	wantMenu = wantDialog = wantToast = wantChoice = wantList = wantWarning = false;
}

unsigned int GalleryMorePanel::GetMinWidth() {
	return root->GetMinXSize();
}

unsigned int GalleryMorePanel::GetMinHeight() {
	return root->GetMinYSize();
}

GalleryTablePanel::GalleryTablePanel(UI* ui) : UIPanel("Table", ui),
	sectioned(false), shownSectioned(false), filled(false), ticked(kTableRows, true) {
	typedef Flexhook::Rule Rule;

	root = new Flexhook(tab, Flexhook::Column);
	root->SetPadding(UI_CONTENT_MARGIN, Tokens::Space::XS, UI_CONTENT_MARGIN, Tokens::Space::XS);
	root->SetGap(Tokens::Space::S);
	root->SetAlign(Flex::AlignStretch);
	Flexhook* bar = root->Add(new Flexhook(root->GetContent(), Flexhook::Row),
		Rule::Fixed(Tokens::Size::Control));
	bar->SetAlign(Flex::AlignCenter);
	bar->Add(new Checkhook(bar->GetContent(), 0, 0, &sectioned, "Sections"));
	table = root->Add(new Tablehook(root->GetContent(), 0, 0, 0, 0), Rule::Grow(1, kTableMinHeight));
	said = root->Add(Line(root->GetContent(), 0, 0, Tokens::Text::Muted, "No row picked"));
	table->SetSelects(true);
	table->SetOnRowClicked([this](int row) { said->SetText("Row %d picked", row + 1); });
	table->SetRowAction(Icons::Plus, [this](int row) { said->SetText("Row %d added", row + 1); });
	table->SetOnTicked([this](int row) {
		ticked[row] = !ticked[row];
		table->SetRowTicked(row, ticked[row]);
		said->SetText(ticked[row] ? "Row %d ticked" : "Row %d cleared", row + 1);
	});
}

// A third of the rows to each heading, in the order they are made, so the rows
// of one heading are already together.
void GalleryTablePanel::PushRows() {
	static const char* const names[] = { "Sturdy", "Glowing", "Jagged", "Of the fox", "Lizard's",
		"Of warding", "Bronze", "Of the mind" };
	static const char* const places[] = { "Helm", "Any armor, shield, belt, boots and gloves",
		"Sword, axe, mace, hammer, polearm, spear, dagger and every throwing weapon", "Ring, amulet" };
	static const char* const headings[] = { "Prefixes", "Suffixes", "Staff mods" };
	const unsigned int nameCount = sizeof(names) / sizeof(names[0]);
	const unsigned int placeCount = sizeof(places) / sizeof(places[0]);
	const unsigned int headingCount = sizeof(headings) / sizeof(headings[0]);

	std::vector<TableRow> rows;
	std::vector<std::string> labels;
	for (unsigned int each = 0; each < kTableRows; each++) {
		const int level = (int)((each * 37) % 60) + 1;
		std::vector<std::string> gives;
		gives.push_back("+" + std::to_string(level) + "-" + std::to_string(level + 10) + " to life");
		if (each % 3 == 1)
			gives.push_back("Adds " + std::to_string(each) + "-" + std::to_string(2 * each + 4) +
				" fire damage over a second line of its own");

		TableRow row;
		row.push_back(each % 6 == 5 ? TableCell() : TableCell().Ticked(ticked[each]).Fixed(each % 6 == 4));
		row.push_back(TableCell(names[each % nameCount]).Colored(each % 5 == 4 ? Tokens::Text::Value : Blue));
		row.push_back(TableCell(places[each % placeCount]));
		row.push_back(TableCell(gives));
		row.push_back(TableCell("Longer than its column"));
		row.push_back(each % 4 == 0 ? TableCell("Rare").Marked(Icons::Check).Numbered(0) :
			TableCell().Numbered(1));
		row.push_back(TableCell(std::to_string(level)).Numbered(level));
		rows.push_back(row);
		labels.push_back(headings[each * headingCount / kTableRows]);
	}
	table->SetRows(rows, sectioned ? TableRows::Runs(labels) : std::vector<TableSection>());
	shownSectioned = sectioned;
}

void GalleryTablePanel::OnDraw() {
	if (!IsActive())
		return;
	if (!filled) {
		std::vector<TableColumn> columns;
		columns.push_back(TableColumn("", CHECK_BOX_SIZE));
		columns.push_back(TableColumn("Name", kTableNameLeast).Sorting());
		columns.push_back(TableColumn("Found on", kTableWordsLeast, 2).Sorting().Wrapping(2));
		columns.push_back(TableColumn("Gives", kTableWordsLeast, 3).Wrapping());
		columns.push_back(TableColumn("Cut short", kTableCutLeast, 0, Tokens::Text::Muted));
		columns.push_back(TableColumn("Rare", 0).Aligned(Center).Sorting());
		columns.push_back(TableColumn("Level", 0, 0, Tokens::Text::Value).Aligned(Right).Sorting());
		table->SetColumns(columns);
	}
	if (!filled || shownSectioned != sectioned)
		PushRows();
	filled = true;
	root->Resize(tab->GetXSize(), tab->GetYSize());
}

bool GalleryTablePanel::OnKey(bool up, BYTE key) {
	return table->SelectKey(up, key);
}

unsigned int GalleryTablePanel::GetMinWidth() {
	return table->GetMinXSize() + 2 * UI_CONTENT_MARGIN;
}

unsigned int GalleryTablePanel::GetMinHeight() {
	return root->GetMinYSize();
}

#endif
