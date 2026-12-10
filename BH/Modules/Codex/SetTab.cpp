#include "SetTab.h"
#include "../../BH.h"
#include "../../Catalogue/Catalogues.h"
#include "../../Catalogue/SetCatalogue.h"
#include "../../Common.h"
#include "../../ItemDescription.h"
#include "../../ItemRarity.h"
#include "../../StringUtil.h"
#include "CodexCells.h"
#include "QueryBuilder.h"

using namespace Drawing;

// The piece takes the larger share: its name carries its set's name as well
// ("Tal Rasha's Fine-Spun Cloth" against "Mesh Belt"). A name too long for what
// it is left goes on to a second line.
#define ST_ITEM_LEAST		110
#define ST_ITEM_WEIGHT		3
#define ST_BASE_LEAST		80
#define ST_BASE_WEIGHT		2

enum { ColumnItem, ColumnBase, ColumnLevel, ColumnCount };

SetTab::SetTab(UI* ui, QueryBuilder* conditions) : UIPanel("Sets", ui),
	conditions(conditions),
	conditionsRevision(0),
	shownSets(0),
	foldOnPush(true),
	shownSummary(-1),
	catalogueLoaded(false),
	columnsSet(false),
	needsRefresh(true) {

	summary = new CodexSummary(tab, CodexSummary::InTable);
	table = summary->GetTable();

	summary->OfferItemRules([this](int row) {
		return row >= 0 && row < (int)results.size() ? results[row].entry->source : NULL;
	}, SetCatalogue::Pieces);
}

// Measures text, so on the first draw rather than as the panel is built.
void SetTab::SetColumns() {
	std::vector<TableColumn> columns(ColumnCount, TableColumn("", 0));
	columns[ColumnItem] = TableColumn("Item", ST_ITEM_LEAST, ST_ITEM_WEIGHT,
		RarityColor(RaritySet)).Sorting().Wrapping();
	columns[ColumnBase] = TableColumn("Base", ST_BASE_LEAST, ST_BASE_WEIGHT).Sorting().Wrapping();
	columns[ColumnLevel] = CodexCells::FigureColumn("Level");
	table->SetColumns(columns);
	columnsSet = true;
}

std::vector<ChatCommand> SetTab::GetCommands() {
	return { { "set", { "sets" }, "<search>", "Opens the Sets tab" } };
}

// What was typed and what the conditions ask, scoped to the pieces of a set. An empty
// search is carried
// by every source, which is what shows the whole list.
void SetTab::RunQuery() {
	StatIndex::Query query;
	query.kind = SetCatalogue::Kind;
	query.criteria.push_back(StatIndex::Criterion::OnText(search));

	// The window's conditions, which every panel offering them asks with, so
	// that the same question can be put to each of them in turn.
	std::vector<StatIndex::Criterion> stats = conditions->GetCriteria();
	query.criteria.insert(query.criteria.end(), stats.begin(), stats.end());

	results = StatIndex::Find(query);
}

// The sections are read off the rows rather than the data, so a filter that
// cuts a set's first piece still names the set over whichever is now first.
void SetTab::PushRows() {
	std::vector<TableRow> rows;
	std::vector<std::string> sets;
	rows.reserve(results.size());
	for (const StatIndex::Result& result : results) {
		const Catalogue::Source& piece = *result.entry->source;
		TableRow row(ColumnCount);
		row[ColumnItem] = TableCell(piece.name);
		row[ColumnBase] = TableCell(piece.baseName);
		row[ColumnLevel] = CodexCells::Figure(CodexCells::RequiredLevel(piece));
		rows.push_back(row);
		sets.push_back(piece.setName);
	}

	const std::vector<TableSection> sections = TableRows::Runs(sets);
	shownSets = (unsigned int)sections.size();
	table->SetRows(rows, sections);	// also lets go of the row picked

	// Not on open, which is usually before the game data has loaded, and not on a
	// filtered table, which would leave every set it did not match unfolded.
	if (foldOnPush && search.empty() && !rows.empty()) {
		table->FoldAll();
		foldOnPush = false;
	}
	shownSummary = -1;
}

// ItemDescription orders and spaces the panel the way the game describes an
// item; the tab only says what goes in it.
std::vector<TooltipLine> SetTab::BuildSummaryLines(const Catalogue::Source& piece) {
	TextColor color = RarityColor(piece.rarity);

	ItemDescription::Description item;
	item.AddTitle(piece.name, color);
	item.AddBase(piece.baseCode, color, piece.modifiers);

	// A piece can ask for a higher level than the base it is made on does.
	if (piece.requiredLevel > item.requirements.level)
		item.requirements.level = piece.requiredLevel;

	item.AddStats(piece.lines, Blue);
	item.AddStats(piece.partialLines, color);

	const Catalogue::Source* set = SetCatalogue::FindBonus(piece.setCode);
	if (set) {
		// The set's other pieces are not listed: they are already on screen either
		// side of the row, and a set as deep as Trang-Oul's would take the panel
		// past the bottom of a 640x480 screen.
		item.AddSection(set->name, Gold, std::vector<std::string>(), color, true);
		item.AddSection("Partial Set Bonus", Gold, set->partialLines, color);
		item.AddSection("Complete Set Bonus", Gold, set->lines, color);
	}
	return ItemDescription::Build(item);
}

// Follows the mouse, falling back to the selection. Rebuilt only when the row
// changes, since the mouse sits on one row for many frames.
void SetTab::UpdateSummary() {
	int row = table->GetHoveredRow();
	if (row < 0)
		row = table->GetSelectedRow();

	// A heading describes nothing: its bonuses are on every one of its pieces.
	if (!IsActive() || row < 0 || row >= (int)results.size()) {
		summary->Hide();
		shownSummary = -1;
		return;
	}

	if (row != shownSummary) {
		const Catalogue::Source& piece = *results[row].entry->source;
		summary->SetLines(BuildSummaryLines(piece), piece.picture);
		shownSummary = row;
	}

	summary->Show(row);
}

void SetTab::Search(const std::string& text) {
	search = ToLower(Trim(text));
	table->SetScrollTop(0);
	needsRefresh = true;
}

// The table is next opened as it was first: unsearched, with every set folded
// and its pieces in the game's own order.
void SetTab::OnClose() {
	summary->Hide();
	shownSummary = -1;
	foldOnPush = true;
	table->SetSort(TableRows::Sort());
	Search("");
}

// The hint the window's search box shows while this panel is in front.
std::string SetTab::GetSearchPlaceholder() {
	return "Search by set, item name, base item or item type";
}

// Counted in pieces and sets rather than lines: the table has headings among
// its pieces, so "3 - 12 of 127" would be a range the user cannot check.
std::string SetTab::GetStatus() {
	if (!catalogueLoaded)
		return "Waiting for game data to finish loading...";
	if (results.empty()) {
		// Everything that was asked for, so a list emptied by a condition does
		// not read as a search that found nothing.
		std::string asked = search.empty() ? "" : ("\"" + search + "\"");
		std::string named = conditions->DescribeConditions();
		if (named.length() > 0)
			asked = asked.empty() ? named : (asked + " and " + named);
		return asked.empty() ? "No set items" : ("No set items match " + asked);
	}

	char line[64];
	sprintf_s(line, sizeof(line), "%u set item%s in %u set%s",
		(unsigned int)results.size(), (results.size() == 1) ? "" : "s",
		shownSets, (shownSets == 1) ? "" : "s");

	// What narrowed the list, after what it came to. A list short because a
	// condition is applied looks the same as one short because there is little
	// to show, and the rows saying so may well be put away.
	std::string named = conditions->DescribeConditions();
	return (named.length() > 0) ? (std::string(line) + " matching " + named) : line;
}

// Enter picks the first match rather than typing a newline.
void SetTab::OnSearchSubmitted() {
	table->SelectFirstRow();
}

unsigned int SetTab::GetMinWidth() {
	return table->GetMinXSize() + 2 * UI_CONTENT_MARGIN;
}

void SetTab::OnDraw() {
	if (!columnsSet)
		SetColumns();
	summary->Fit();

	// The catalogues are read on the thread that read the tables, which can
	// finish either before this tab exists or after it has drawn a frame.
	if (!catalogueLoaded && Catalogue::Loaded()) {
		catalogueLoaded = true;
		// Said from here on, and not while the catalogue is still to load.
		table->SetEmptyText("No set items match");
		needsRefresh = true;
	}

	// Changed while this panel was behind another as readily as while it was
	// in front, the conditions belonging to the window rather than to a panel.
	if (conditionsRevision != conditions->GetRevision()) {
		conditionsRevision = conditions->GetRevision();
		table->SetScrollTop(0);
		needsRefresh = true;
	}

	if (needsRefresh) {
		// Suspended rather than cleared, so clearing the search restores the
		// user's folds. A condition narrows the table the same way a search does,
		// and a set whose only matching piece is folded away is a match the
		// player cannot see.
		table->SetFoldingSuspended(!search.empty() ||
			conditions->GetActiveCount() > 0);
		RunQuery();
		PushRows();
		needsRefresh = false;
	}

	// The mouse and the selection move on the input thread, so catch up here.
	UpdateSummary();
}

bool SetTab::OnKey(bool up, BYTE key) {
	return table->SelectKey(up, key);
}
