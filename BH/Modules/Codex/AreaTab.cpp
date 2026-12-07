#include "AreaTab.h"
#include <algorithm>
#include "../../Common.h"
#include "../../StringUtil.h"
#include "BestiaryView.h"

using namespace Bestiary;
using namespace Drawing;
using BestiaryView::Page;

// Between two columns of counts, and before the first of them, which follows
// the level.
#define AT_COLUMN_GAP		Tokens::Space::S
#define AT_ELEMENTS_GAP		Tokens::Space::M

// The pane holds a name and six figures to a row, so it takes about as much of
// the panel as the list does.
#define AT_PANE_PERCENT		44
#define AT_PANE_LEAST		280
#define AT_PANE_MOST		380

// A box an area level is typed in, which is two figures.
#define AT_LEVEL_BOX		36
#define AT_LEVEL_SAMPLE		"00"

#define AT_PART_GAP			Tokens::Space::M

namespace {

std::string ActName(int act) {
	return "Act " + std::to_string(act);
}

// A town has no level, and neither has the ground a dungeon is entered from.
std::string Place(const Area& area, const Population& population) {
	return population.level > 0 ?
		ActName(area.act) + " - Level " + std::to_string(population.level) : ActName(area.act);
}

}	// namespace

AreaTab::AreaTab(UI* ui, unsigned int* difficulty) : UIPanel("Areas", ui),
	difficulty(difficulty),
	shownDifficulty(*difficulty),
	shownCount(0),
	shownSummary(-1),
	loaded(false),
	columnsSet(false),
	needsRefresh(true),
	keepSelection(false),
	wanted(-1) {
	typedef Flexhook::Rule Rule;

	summary = new CodexSummary(tab);
	summary->SetHint("Select an area to view");
	summary->SetPaneShare(AT_PANE_PERCENT, AT_PANE_LEAST, AT_PANE_MOST);
	list = summary->GetList();
	list->SetGroupColor(Tokens::Text::Heading);

	Flexhook* bar = summary->GetToolbar();
	BestiaryView::AddDifficulty(bar, difficulty);
	bar->AddSpace(0, 1);
	Texthook* label = bar->Add(new Texthook(bar->GetContent(), 0, 0, "Area level"));
	label->SetColor(Tokens::Text::Label);
	bar->AddSpace(Tokens::Space::S);
	lowest = bar->Add(new Inputhook(bar->GetContent(), 0, 0, AT_LEVEL_BOX, ""),
		Rule::Fixed(AT_LEVEL_BOX));
	bar->AddSpace(Tokens::Space::S);
	Texthook* between = bar->Add(new Texthook(bar->GetContent(), 0, 0, "to"));
	between->SetColor(Tokens::Text::Label);
	bar->AddSpace(Tokens::Space::S);
	highest = bar->Add(new Inputhook(bar->GetContent(), 0, 0, AT_LEVEL_BOX, ""),
		Rule::Fixed(AT_LEVEL_BOX));

	// An empty box is no limit, which is what its hint says.
	lowest->SetPlaceholder("Any");
	highest->SetPlaceholder("Any");
	for (Inputhook* box : { lowest, highest }) {
		box->SetCompact(true);
		box->SetSelectOnFocus(true);
		box->SetColor(Tokens::Text::Value);
	}
}

void AreaTab::SetLinks(std::function<void(int)> monster) {
	toMonster = monster;
}

std::vector<ChatCommand> AreaTab::GetCommands() {
	return { { "area", { "areas" }, "<search>", "Opens the Areas tab" } };
}

void AreaTab::Open(int area) {
	wanted = area;
}

// Measures text, so on the first draw rather than as the panel is built.
void AreaTab::SetColumns() {
	const unsigned int element = BestiaryView::ImmuneColumnWidth();
	const unsigned int level = (std::max)(BestiaryView::TextWidth("Level"),
		BestiaryView::TextWidth(AT_LEVEL_SAMPLE));

	std::vector<ListColumn> columns;
	columns.push_back(ListColumn("Name", 0, 1, 0, Tokens::Text::Body, Tokens::Text::Selected));
	columns.push_back(ListColumn("Level", level, 0, AT_COLUMN_GAP, Tokens::Text::Value));
	for (int each = 0; each < ElementCount; each++)
		columns.push_back(BestiaryView::ElementColumn((Element)each, element,
			each == 0 ? AT_ELEMENTS_GAP : AT_COLUMN_GAP));
	list->SetColumns(columns);
	columnsSet = true;
}

void AreaTab::PushRows() {
	const Book& book = All();
	const Difficulty at = (Difficulty)shownDifficulty;
	const int kept = keepSelection && list->GetSelectedRow() >= 0 &&
		list->GetSelectedRow() < (int)rowAreas.size() ? rowAreas[list->GetSelectedRow()] : -1;
	keepSelection = false;

	std::vector<ListRow> rows;
	rowAreas.clear();
	shownCount = 0;

	int act = 0;
	for (size_t place = 0; place < book.areas.size(); place++) {
		const Area& area = book.areas[place];
		const Population& population = area.forms[at];
		if (!span.Holds(population.level))
			continue;
		if (!search.empty() && area.search.find(search) == std::string::npos)
			continue;

		// The book lists the areas act by act.
		if (area.act != act) {
			act = area.act;
			rows.push_back(ListRow({ ActName(act) }, true));
			rowAreas.push_back(-1);
		}

		ListRow row;
		row.cells.push_back(area.name);
		row.colors.push_back(Disabled);
		row.cells.push_back(population.level > 0 ? std::to_string(population.level) : "");
		row.colors.push_back(Disabled);
		for (int each = 0; each < ElementCount; each++) {
			// A count of none says something only where there is something to count.
			BestiaryView::Cell cell = BestiaryView::ImmuneCell(population.immune[each],
				(Element)each);
			row.cells.push_back(population.monsters.empty() ? "" : cell.text);
			row.colors.push_back(cell.color);
		}
		rows.push_back(row);
		rowAreas.push_back((int)place);
		shownCount++;
	}

	list->SetRows(rows);	// also clears the selection
	shownSummary = -1;

	int row = RowOf(kept);
	if (row >= 0)
		list->SetSelectedRow(row);
}

int AreaTab::RowOf(int area) {
	if (area < 0)
		return -1;
	for (size_t row = 0; row < rowAreas.size(); row++) {
		if (rowAreas[row] == area)
			return (int)row;
	}
	return -1;
}

void AreaTab::OpenWanted() {
	const int area = wanted.exchange(-1);
	const Book& book = All();
	if (area < 0 || area >= (int)book.areas.size())
		return;

	shownDifficulty = *difficulty;
	if (!span.Holds(book.areas[area].forms[shownDifficulty].level)) {
		lowest->Clear();
		highest->Clear();
		span = BestiaryText::LevelSpan();
	}
	list->SetFoldingSuspended(!search.empty() || span.IsSet());
	PushRows();
	needsRefresh = false;

	int row = RowOf(area);
	if (row >= 0) {
		BestiaryView::Reveal(list, row);
		pointer.Rest();
	}
}

std::vector<TooltipLine> AreaTab::Lines(int place) {
	const Book& book = All();
	const Area& area = book.areas[place];
	const Population& population = area.forms[shownDifficulty];

	std::vector<TooltipLine> lines;
	lines.push_back(TooltipLine(area.name, Tokens::Text::Title));
	lines.push_back(TooltipLine(Place(area, population), Tokens::Text::Muted));
	if (population.monsters.empty())
		return lines;

	lines.push_back(TooltipLine(""));
	lines.push_back(TooltipLine("Immune monsters", Tokens::Text::Label));
	for (int each = 0; each < ElementCount; each++) {
		BestiaryView::Cell cell = BestiaryView::ImmuneCell(population.immune[each], (Element)each);
		lines.push_back(TooltipLine(std::string(ElementNames[each]) + " " + cell.text, cell.color));
	}

	lines.push_back(TooltipLine(""));
	for (int monster : population.monsters)
		lines.push_back(TooltipLine(book.monsters[monster].name,
			BestiaryView::NameColor(book.monsters[monster])));
	return lines;
}

void AreaTab::FillPane(Scrollhook* pane, unsigned int width, int place) {
	const Book& book = All();
	const Area& area = book.areas[place];
	const Difficulty at = (Difficulty)shownDifficulty;
	const Population& population = area.forms[at];

	Page page(pane, width);
	page.Centred(area.name, Tokens::Text::Title);
	page.Centred(Place(area, population), Tokens::Text::Muted);
	if (population.monsters.empty()) {
		page.Gap(AT_PART_GAP);
		page.Centred("Nothing is fought here.", Tokens::Text::Muted);
		return;
	}

	// Every row of figures is under the one line of headings, and a name has
	// what the six columns leave it.
	const BestiaryView::ElementColumns columns = page.Columns(BestiaryView::ResistColumnWidth());
	const unsigned int nameRoom = columns.left;

	page.Gap(AT_PART_GAP);
	page.ElementHeadings(page.Row(), columns);
	unsigned int row = page.Row();
	page.Left(row, 0, "Immune monsters", Tokens::Text::Label, nameRoom);
	page.Immunities(row, columns, population.immune);

	// The area lists its monsters kind by kind.
	int kind = -1;
	for (int monster : population.monsters) {
		const Monster& found = book.monsters[monster];
		if (found.kind != kind) {
			kind = found.kind;
			page.Gap(AT_PART_GAP);
			page.Left(page.Row(), 0, BestiaryView::KindHeadings[kind], Tokens::Text::Label, nameRoom);
		}
		row = page.Row();
		page.Link(row, 0, found.name, nameRoom, [this, monster]() {
			if (toMonster)
				toMonster(monster);
		});
		page.Resists(row, columns, found.forms[at].resists);
	}
}

// Follows the mouse, falling back to the selection, and stays as it is while
// the pointer is on the pane: the pane is clicked, and what is under the
// pointer must not change on its way there. A row a link has just chosen is
// described whatever the pointer is over, until the pointer moves.
void AreaTab::UpdateSummary() {
	int row = list->GetSelectedRow();
	if (!pointer.IsResting()) {
		const int hovered = list->GetHoveredRow();
		if (hovered >= 0)
			row = hovered;
		else if (summary->IsHeld() && shownSummary >= 0)
			row = shownSummary;
	}

	bool describable = IsActive() && row >= 0 && row < (int)rowAreas.size() && rowAreas[row] >= 0;
	if (!describable) {
		summary->Hide();
		shownSummary = -1;
		return;
	}

	if (row != shownSummary) {
		const int area = rowAreas[row];
		summary->SetContent(Lines(area), [this, area](Scrollhook* pane, unsigned int width) {
			FillPane(pane, width, area);
		});
		shownSummary = row;
	}

	summary->Show();
}

void AreaTab::Search(const std::string& text) {
	// A panel coming forward is told what the box holds, which is usually what it
	// held when the panel was last in front: the list and the row chosen in it are
	// then as they were left.
	const std::string asked = ToLower(Trim(text));
	if (asked == search)
		return;
	search = asked;
	list->SetScrollTop(0);
	needsRefresh = true;
}

// The levels asked for are put back with the search, so the panel opens on
// every area.
void AreaTab::OnClose() {
	summary->Hide();
	shownSummary = -1;
	lowest->Clear();
	highest->Clear();
	Search("");
}

std::string AreaTab::GetSearchPlaceholder() {
	return "Search by area name or act";
}

std::string AreaTab::GetStatus() {
	if (!loaded)
		return "Waiting for game data to finish loading...";

	// Everything that was asked for, so a list emptied by the levels does not
	// read as a search that found nothing.
	const std::string levels = BestiaryText::Describe(span);
	if (shownCount == 0) {
		std::string asked = search.empty() ? "" : ("\"" + search + "\"");
		if (!levels.empty())
			asked += (asked.empty() ? "" : " at ") + levels;
		return asked.empty() ? "No areas" : ("No areas match " + asked);
	}

	char line[64];
	sprintf_s(line, sizeof(line), "%u area%s in %s", shownCount, (shownCount == 1) ? "" : "s",
		DifficultyNames[shownDifficulty]);
	return levels.empty() ? line : (std::string(line) + " at " + levels);
}

// Row 0 is a heading, so enter takes the first row holding an area.
void AreaTab::OnSearchSubmitted() {
	for (unsigned int row = 0; row < rowAreas.size(); row++) {
		if (rowAreas[row] >= 0) {
			list->SetSelectedRow((int)row);
			break;
		}
	}
}

void AreaTab::OnDraw() {
	summary->Fit();

	// The book is put together the first time it is asked for once the game's
	// tables and strings are both in, which can be after this tab has drawn.
	if (!loaded) {
		loaded = !All().areas.empty();
		if (!loaded)
			return;
		needsRefresh = true;
	}
	if (!columnsSet)
		SetColumns();

	if (shownDifficulty != *difficulty) {
		shownDifficulty = *difficulty;
		needsRefresh = true;
		keepSelection = true;
	}

	const BestiaryText::LevelSpan asked = BestiaryText::ReadSpan(lowest->GetText(),
		highest->GetText());
	if (asked != span) {
		span = asked;
		list->SetScrollTop(0);
		needsRefresh = true;
		keepSelection = true;
	}

	if (wanted >= 0)
		OpenWanted();

	if (needsRefresh) {
		// Suspended rather than cleared, so letting go of what narrowed the list
		// restores the folds. An act folded away would hide what was asked for.
		list->SetFoldingSuspended(!search.empty() || span.IsSet());
		PushRows();
		needsRefresh = false;
	}

	// The mouse and the selection move on the input thread, so catch up here.
	UpdateSummary();
}

bool AreaTab::OnKey(bool up, BYTE key) {
	return BestiaryView::ListKey(list, up, key);
}
