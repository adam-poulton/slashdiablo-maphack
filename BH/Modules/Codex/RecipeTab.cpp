#include "RecipeTab.h"
#include "../../BH.h"
#include "../../Catalogue/Catalogues.h"
#include "../../Catalogue/RecipeCatalogue.h"
#include "../../Common.h"
#include "../../ItemDescription.h"
#include "../../ItemRarity.h"
#include "../../StringUtil.h"

using namespace Drawing;

// What a recipe takes is the longer of the two, and both go on to further
// lines where they are too long for what the table gives them.
#define RC_MAKES_LEAST		110
#define RC_MAKES_WEIGHT		2
#define RC_TAKES_LEAST		140
#define RC_TAKES_WEIGHT		3

// A recipe's description is a few short lines, and what it takes is long, so
// the pane has less of the panel than it has beside the items.
#define RC_PANE_PERCENT		36
#define RC_PANE_LEAST		240
#define RC_PANE_MOST		320

enum { ColumnMakes, ColumnTakes, ColumnCount };

RecipeTab::RecipeTab(UI* ui) : UIPanel("Recipes", ui),
	shownHeadings(0),
	foldOnPush(true),
	shownSummary(-1),
	catalogueLoaded(false),
	columnsSet(false),
	needsRefresh(true) {

	summary = new CodexSummary(tab, CodexSummary::InTable);
	summary->SetPaneShare(RC_PANE_PERCENT, RC_PANE_LEAST, RC_PANE_MOST);
	table = summary->GetTable();
}

// Measures text, so on the first draw rather than as the panel is built.
void RecipeTab::SetColumns() {
	std::vector<TableColumn> columns(ColumnCount, TableColumn("", 0));
	columns[ColumnMakes] = TableColumn("Makes", RC_MAKES_LEAST, RC_MAKES_WEIGHT).Sorting().Wrapping();
	columns[ColumnTakes] = TableColumn("Takes", RC_TAKES_LEAST, RC_TAKES_WEIGHT,
		Tokens::Text::Value).Wrapping();
	table->SetColumns(columns);
	columnsSet = true;
}

std::vector<ChatCommand> RecipeTab::GetCommands() {
	return { { "cube", { "recipe", "recipes" }, "<search>",
		"Opens the Recipes tab" } };
}

// One text criterion, scoped to the recipes. An empty search is carried by
// every source, which is what shows the whole list.
void RecipeTab::RunQuery() {
	StatIndex::Query query;
	query.kind = RecipeCatalogue::Kind;
	query.criteria.push_back(StatIndex::Criterion::OnText(search));
	results = StatIndex::Find(query);
}

// The index answers in the order the catalogue lists its recipes, which already
// has the ones sharing a heading next to each other, so a section starts
// wherever the answer moves on to the next one.
void RecipeTab::PushRows() {
	std::vector<TableRow> rows;
	std::vector<std::string> headings;
	rows.reserve(results.size());
	for (const StatIndex::Result& result : results) {
		const Catalogue::Source& recipe = *result.entry->source;
		TableRow row(ColumnCount);
		// A recipe makes whatever quality of item it makes, so what it makes is in
		// that item's colour, which is the row's to say and not the column's.
		row[ColumnMakes] = TableCell(recipe.name).Colored(RarityColor(recipe.rarity));
		row[ColumnTakes] = TableCell(recipe.ingredients);
		rows.push_back(row);
		headings.push_back(recipe.heading);
	}

	const std::vector<TableSection> sections = TableRows::Runs(headings);
	shownHeadings = (unsigned int)sections.size();
	table->SetRows(rows, sections);	// also lets go of the row picked

	// Not on open, which is usually before the game data has loaded, and not on
	// a filtered table, which would leave every heading it did not match unfolded.
	if (foldOnPush && search.empty() && !rows.empty()) {
		table->FoldAll();
		foldOnPush = false;
	}
	shownSummary = -1;
}

// ItemDescription orders and spaces the panel the way the game describes a
// recipe; the tab only says what goes in it.
std::vector<TooltipLine> RecipeTab::BuildSummaryLines(
		const Catalogue::Source& recipe) {
	ItemDescription::Recipe cube;
	cube.name = recipe.name;
	cube.nameColor = NameColor(recipe.rarity);
	cube.ingredients = recipe.ingredients;
	cube.AddStats(recipe.lines, Blue);
	cube.AddStats(recipe.notes, Grey, true);
	return ItemDescription::Build(cube);
}

// Follows the mouse, falling back to the selection. Rebuilt only when the row
// changes, since the mouse sits on one row for many frames.
void RecipeTab::UpdateSummary() {
	int row = table->GetHoveredRow();
	if (row < 0)
		row = table->GetSelectedRow();

	// A heading describes nothing of its own; it only gathers its recipes up.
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

void RecipeTab::Search(const std::string& text) {
	search = ToLower(Trim(text));
	table->SetScrollTop(0);
	needsRefresh = true;
}

// The table is next opened as it was first: unsearched, with every heading
// folded and its recipes in the order the cube's table has them.
void RecipeTab::OnClose() {
	summary->Hide();
	shownSummary = -1;
	foldOnPush = true;
	table->SetSort(TableRows::Sort());
	Search("");
}

// The hint the window's search box shows while this panel is in front.
std::string RecipeTab::GetSearchPlaceholder() {
	return "Search by what a recipe makes or what it takes";
}

std::string RecipeTab::GetStatus() {
	if (!catalogueLoaded)
		return "Waiting for game data to finish loading...";
	if (results.empty())
		return "No recipes match \"" + search + "\"";

	char line[64];
	sprintf_s(line, sizeof(line), "%u recipe%s in %u group%s",
		(unsigned int)results.size(), (results.size() == 1) ? "" : "s",
		shownHeadings, (shownHeadings == 1) ? "" : "s");
	return line;
}

// Enter picks the first match rather than typing a newline.
void RecipeTab::OnSearchSubmitted() {
	table->SelectFirstRow();
}

unsigned int RecipeTab::GetMinWidth() {
	return table->GetMinXSize() + 2 * UI_CONTENT_MARGIN;
}

void RecipeTab::OnDraw() {
	if (!columnsSet)
		SetColumns();
	summary->Fit();

	// The catalogues are read on the thread that read the tables, which can
	// finish either before this tab exists or after it has drawn a frame.
	if (!catalogueLoaded && Catalogue::Loaded()) {
		catalogueLoaded = true;
		// Said from here on, and not while the catalogue is still to load.
		table->SetEmptyText("No recipes match");
		needsRefresh = true;
	}

	if (needsRefresh) {
		RunQuery();
		// Suspended rather than cleared, so clearing the search restores the
		// user's folds.
		table->SetFoldingSuspended(!search.empty());
		PushRows();
		needsRefresh = false;
	}

	// The mouse and the selection move on the input thread, so catch up here.
	UpdateSummary();
}

bool RecipeTab::OnKey(bool up, BYTE key) {
	return table->SelectKey(up, key);
}
