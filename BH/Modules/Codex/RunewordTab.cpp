#include "RunewordTab.h"
#include "../../BH.h"
#include "../../Catalogue/Catalogues.h"
#include "../../Catalogue/RunewordCatalogue.h"
#include "../../Common.h"
#include "../../ItemDescription.h"
#include "../../ItemRarity.h"
#include "../../StringUtil.h"
#include "CodexCells.h"
#include "QueryBuilder.h"

using namespace Drawing;

// The runes take what the names leave, "Jah + Mal + Jah + Sur + Jah + Ber"
// being what needs the room, and go on to a second line where that is too
// little.
#define RW_RUNES_LEAST		120
#define RW_RUNES_WEIGHT		1

enum { ColumnName, ColumnRunes, ColumnLevel, ColumnCount };

RunewordTab::RunewordTab(UI* ui, QueryBuilder* conditions) : UIPanel("Runewords", ui),
	conditions(conditions),
	conditionsRevision(0),
	shownSummary(-1),
	catalogueLoaded(false),
	columnsSet(false),
	needsRefresh(true) {

	summary = new CodexSummary(tab, CodexSummary::InTable);
	table = summary->GetTable();
}

// Measures text, so once the catalogue is in rather than as the panel is built.
// A name is never cut or wrapped, so its column is as wide as the longest of
// every runeword, whichever of them a search leaves: the columns stay where
// they are as the rows change.
void RunewordTab::SetColumns() {
	unsigned int name = 0;
	for (const Catalogue::Source& source : RunewordCatalogue::Sources())
		name = (std::max)(name, Tablehook::WidthOf(source.name));

	// The name as the item it makes, the runes in the colour a rune is given.
	std::vector<TableColumn> columns(ColumnCount, TableColumn("", 0));
	columns[ColumnName] = TableColumn("Name", name, 0, RarityColor(RarityRuneword)).Sorting();
	columns[ColumnRunes] = TableColumn("Runes", RW_RUNES_LEAST, RW_RUNES_WEIGHT,
		RarityColor(RarityRune)).Wrapping();
	columns[ColumnLevel] = CodexCells::FigureColumn("Level");
	table->SetColumns(columns);
	columnsSet = true;
}

std::vector<ChatCommand> RunewordTab::GetCommands() {
	return { { "rw", { "runewords" }, "<search>", "Opens the Runewords tab" } };
}

// What was typed and what the conditions ask, scoped to the runewords. An empty
// search is carried by
// every source, which is what shows the whole list.
void RunewordTab::RunQuery() {
	StatIndex::Query query;
	query.kind = RunewordCatalogue::Kind;
	query.criteria.push_back(StatIndex::Criterion::OnText(search));

	// The window's conditions, which every panel offering them asks with, so
	// that the same question can be put to each of them in turn.
	std::vector<StatIndex::Criterion> stats = conditions->GetCriteria();
	query.criteria.insert(query.criteria.end(), stats.begin(), stats.end());

	results = StatIndex::Find(query);
}

void RunewordTab::PushRows() {
	std::vector<TableRow> rows;
	rows.reserve(results.size());
	for (const StatIndex::Result& result : results) {
		const Catalogue::Source& source = *result.entry->source;
		TableRow row(ColumnCount);
		row[ColumnName] = TableCell(source.name);
		row[ColumnRunes] = TableCell(source.ingredients);
		row[ColumnLevel] = CodexCells::Figure(source.requiredLevel);
		rows.push_back(row);
	}
	table->SetRows(rows);	// also lets go of the row picked
	shownSummary = -1;
}

// ItemDescription orders and spaces the panel the way the game describes a
// recipe; the tab only says what goes in it.
std::vector<TooltipLine> RunewordTab::BuildSummaryLines(
		const Catalogue::Source& source) {
	ItemDescription::Recipe runeword;
	runeword.name = source.name;
	runeword.nameColor = RarityColor(source.rarity);
	runeword.appliesTo = source.itemType;
	runeword.ingredients = source.ingredients;
	runeword.ingredientColor = RarityColor(RarityRune);
	// A runeword goes in any of a range of bases, so it carries no strength or
	// dexterity of its own.
	runeword.requirements.level = source.requiredLevel;
	runeword.AddStats(source.lines, Blue);
	return ItemDescription::Build(runeword);
}

// Follows the mouse, falling back to the selection. Rebuilt only when the row
// changes, since the mouse sits on one row for many frames.
void RunewordTab::UpdateSummary() {
	int row = table->GetHoveredRow();
	if (row < 0)
		row = table->GetSelectedRow();

	if (!IsActive() || row < 0 || row >= (int)results.size()) {
		summary->Hide();
		shownSummary = -1;
		return;
	}

	if (row != shownSummary) {
		summary->SetLines(BuildSummaryLines(*results[row].entry->source));
		shownSummary = row;
	}

	summary->Show(row);
}

void RunewordTab::Search(const std::string& text) {
	search = ToLower(Trim(text));
	table->SetScrollTop(0);
	needsRefresh = true;
}

// The table is next opened as it was first: unsearched, and in order of name.
void RunewordTab::OnClose() {
	summary->Hide();
	shownSummary = -1;
	table->SetSort(TableRows::Sort());
	Search("");
}

// The hint the window's search box shows while this panel is in front.
std::string RunewordTab::GetSearchPlaceholder() {
	return "Search by runeword name, rune or item type";
}

// Follows the scroll position as well as the rows, so it is read per frame.
std::string RunewordTab::GetStatus() {
	if (!catalogueLoaded)
		return "Waiting for game data to finish loading...";
	if (results.empty()) {
		// Everything that was asked for, so a list emptied by a condition does
		// not read as a search that found nothing.
		std::string asked = search.empty() ? "" : ("\"" + search + "\"");
		std::string named = conditions->DescribeConditions();
		if (named.length() > 0)
			asked = asked.empty() ? named : (asked + " and " + named);
		return asked.empty() ? "No runewords" : ("No runewords match " + asked);
	}

	char line[64];
	if (table->GetMaxScrollTop() > 0) {
		sprintf_s(line, sizeof(line), "%u - %u of %u runewords",
			table->GetFirstVisibleRow() + 1, table->GetLastVisibleRow(),
			(unsigned int)results.size());
	} else {
		sprintf_s(line, sizeof(line), "%u runeword%s", (unsigned int)results.size(),
			(results.size() == 1) ? "" : "s");
	}

	// What narrowed the list, after what it came to. A list short because a
	// condition is applied looks the same as one short because there is little
	// to show, and the rows saying so may well be put away.
	std::string named = conditions->DescribeConditions();
	return (named.length() > 0) ? (std::string(line) + " matching " + named) : line;
}

// Enter picks the first match rather than typing a newline.
void RunewordTab::OnSearchSubmitted() {
	table->SelectFirstRow();
}

unsigned int RunewordTab::GetMinWidth() {
	return table->GetMinXSize() + 2 * UI_CONTENT_MARGIN;
}

void RunewordTab::OnDraw() {
	// The catalogues are read on the thread that read the tables, which can
	// finish either before this tab exists or after it has drawn a frame.
	if (!catalogueLoaded && Catalogue::Loaded()) {
		catalogueLoaded = true;
		// Said from here on, and not while the catalogue is still to load.
		table->SetEmptyText("No runewords match");
		needsRefresh = true;
	}
	if (catalogueLoaded && !columnsSet)
		SetColumns();
	summary->Fit();

	// Changed while this panel was behind another as readily as while it was
	// in front, the conditions belonging to the window rather than to a panel.
	if (conditionsRevision != conditions->GetRevision()) {
		conditionsRevision = conditions->GetRevision();
		table->SetScrollTop(0);
		needsRefresh = true;
	}

	if (needsRefresh) {
		RunQuery();
		PushRows();
		needsRefresh = false;
	}

	// The mouse and the scroll position move on the input thread, so catch up here.
	UpdateSummary();
}

bool RunewordTab::OnKey(bool up, BYTE key) {
	return table->SelectKey(up, key);
}
