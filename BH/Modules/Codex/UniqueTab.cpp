#include "UniqueTab.h"
#include "../../BH.h"
#include "../../Catalogue/BaseItemCatalogue.h"
#include "../../Catalogue/Catalogues.h"
#include "../../Catalogue/UniqueCatalogue.h"
#include "../../Common.h"
#include "../../ItemDescription.h"
#include "../../ItemRarity.h"
#include "../../StringUtil.h"
#include "CodexCells.h"
#include "QueryBuilder.h"

using namespace Drawing;

// The unique's own name takes the larger share, being the longer of the two
// ("Bul-Kathos' Tribal Guardian" against "Ceremonial Javelin"). A name too long
// for what it is left goes on to a second line.
#define UQ_NAME_LEAST		110
#define UQ_NAME_WEIGHT		3
#define UQ_BASE_LEAST		80
#define UQ_BASE_WEIGHT		2

#define UQ_GROUP_LABEL		"Group by base type"

// What a unique whose base the tables do not carry is listed under.
#define UQ_NO_TYPE			"Other"

enum { ColumnName, ColumnBase, ColumnLevel, ColumnCount };

UniqueTab::UniqueTab(UI* ui, QueryBuilder* conditions) : UIPanel("Uniques", ui),
	conditions(conditions),
	conditionsRevision(0),
	grouped(false),
	shownGrouped(false),
	shownTypes(0),
	foldOnPush(true),
	shownSummary(-1),
	catalogueLoaded(false),
	columnsSet(false),
	needsRefresh(true) {

	summary = new CodexSummary(tab, CodexSummary::InTable);
	table = summary->GetTable();

	Flexhook* bar = summary->GetToolbar();
	bar->Add(new Checkhook(bar->GetContent(), 0, 0, &grouped, UQ_GROUP_LABEL));

	summary->OfferItemRules([this](int row) {
		return row >= 0 && row < (int)rowSources.size() ? rowSources[row] : NULL;
	}, UniqueCatalogue::Sources);
}

std::vector<ChatCommand> UniqueTab::GetCommands() {
	return { { "uni", { "uniques" }, "<search>", "Opens the Uniques tab" } };
}

// Measures text, so on the first draw rather than as the panel is built.
void UniqueTab::SetColumns() {
	std::vector<TableColumn> columns(ColumnCount, TableColumn("", 0));
	columns[ColumnName] = TableColumn("Name", UQ_NAME_LEAST, UQ_NAME_WEIGHT,
		RarityColor(RarityUnique)).Sorting().Wrapping();
	columns[ColumnBase] = TableColumn("Base", UQ_BASE_LEAST, UQ_BASE_WEIGHT).Sorting().Wrapping();
	columns[ColumnLevel] = CodexCells::FigureColumn("Level");
	table->SetColumns(columns);
	columnsSet = true;
}

// What was typed and what the conditions ask, scoped to the uniques. An empty
// search is carried by
// every source, which is what shows the whole list.
void UniqueTab::RunQuery() {
	StatIndex::Query query;
	query.kind = UniqueCatalogue::Kind;
	query.criteria.push_back(StatIndex::Criterion::OnText(search));

	// The window's conditions, which every panel offering them asks with, so
	// that the same question can be put to each of them in turn.
	std::vector<StatIndex::Criterion> stats = conditions->GetCriteria();
	query.criteria.insert(query.criteria.end(), stats.begin(), stats.end());

	results = StatIndex::Find(query);
}

bool UniqueTab::IsNarrowed() {
	return !search.empty() || conditions->GetActiveCount() > 0;
}

// The index answers by name. Gathered, the kinds of base are in the order the
// Bases panel has them, which walks the weapons, then the armour, then the
// rest, and the uniques of a kind stay in order of name.
void UniqueTab::PushRows() {
	rowSources.clear();
	rowSources.reserve(results.size());
	for (const StatIndex::Result& result : results)
		rowSources.push_back(result.entry->source);

	std::vector<TableSection> sections;
	if (shownGrouped) {
		std::vector<std::string> types, ranked;
		for (const Catalogue::Source* source : rowSources)
			types.push_back(source->itemType.empty() ? UQ_NO_TYPE : source->itemType);
		for (const Catalogue::Source& base : BaseItemCatalogue::Sources()) {
			if (ranked.empty() || ranked.back() != base.itemType)
				ranked.push_back(base.itemType);
		}

		std::vector<const Catalogue::Source*> gathered;
		std::vector<std::string> labels;
		for (unsigned int place : TableRows::Gathered(types, ranked)) {
			gathered.push_back(rowSources[place]);
			labels.push_back(types[place]);
		}
		rowSources = gathered;
		sections = TableRows::Runs(labels);
	}
	shownTypes = (unsigned int)sections.size();

	std::vector<TableRow> rows;
	rows.reserve(rowSources.size());
	for (const Catalogue::Source* source : rowSources) {
		TableRow row(ColumnCount);
		row[ColumnName] = TableCell(source->name);
		row[ColumnBase] = TableCell(source->baseName);
		row[ColumnLevel] = CodexCells::Figure(CodexCells::RequiredLevel(*source));
		rows.push_back(row);
	}
	table->SetRows(rows, sections);	// also lets go of the row picked

	// Not on open, which is usually before the game data has loaded, and not
	// on a narrowed table, which would leave every kind it did not match open.
	if (foldOnPush && shownGrouped && !IsNarrowed() && !rows.empty()) {
		table->FoldAll();
		foldOnPush = false;
	}
	shownSummary = -1;
}

// ItemDescription orders and spaces the panel the way the game describes an
// item; the tab only says what goes in it.
std::vector<TooltipLine> UniqueTab::BuildSummaryLines(const Catalogue::Source& source) {
	TextColor color = RarityColor(source.rarity);

	ItemDescription::Description item;
	item.AddTitle(source.name, color);
	item.AddBase(source.baseCode, color, source.modifiers);

	// A unique can ask for a higher level than the base it is made on does.
	if (source.requiredLevel > item.requirements.level)
		item.requirements.level = source.requiredLevel;

	item.AddStats(source.lines, Blue);
	return ItemDescription::Build(item);
}

// Follows the mouse, falling back to the selection. Rebuilt only when the row
// changes, since the mouse sits on one row for many frames.
void UniqueTab::UpdateSummary() {
	int row = table->GetHoveredRow();
	if (row < 0)
		row = table->GetSelectedRow();

	if (!IsActive() || row < 0 || row >= (int)rowSources.size()) {
		summary->Hide();
		shownSummary = -1;
		return;
	}

	if (row != shownSummary) {
		const Catalogue::Source& source = *rowSources[row];
		summary->SetLines(BuildSummaryLines(source), source.picture);
		shownSummary = row;
	}

	summary->Show(row);
}

void UniqueTab::Search(const std::string& text) {
	search = ToLower(Trim(text));
	table->SetScrollTop(0);
	needsRefresh = true;
}

// The table is next opened as it was first: unsearched, in order of name, and
// with the kinds of base folded where it is gathered under them.
void UniqueTab::OnClose() {
	summary->Hide();
	shownSummary = -1;
	foldOnPush = true;
	table->SetSort(TableRows::Sort());
	Search("");
}

// The hint the window's search box shows while this panel is in front.
std::string UniqueTab::GetSearchPlaceholder() {
	return "Search by unique name, base item or item type";
}

// Follows the scroll position as well as the rows, so it is read per frame.
std::string UniqueTab::GetStatus() {
	if (!catalogueLoaded)
		return "Waiting for game data to finish loading...";
	if (results.empty()) {
		// Everything that was asked for, so a list emptied by a condition does
		// not read as a search that found nothing.
		std::string asked = search.empty() ? "" : ("\"" + search + "\"");
		std::string named = conditions->DescribeConditions();
		if (named.length() > 0)
			asked = asked.empty() ? named : (asked + " and " + named);
		return asked.empty() ? "No uniques" : ("No uniques match " + asked);
	}

	// Gathered, the table's lines are headings as well as uniques, so a range of
	// them would be one the user cannot check.
	char line[64];
	if (shownGrouped) {
		sprintf_s(line, sizeof(line), "%u unique%s in %u base type%s",
			(unsigned int)results.size(), (results.size() == 1) ? "" : "s",
			shownTypes, (shownTypes == 1) ? "" : "s");
	} else if (table->GetMaxScrollTop() > 0) {
		sprintf_s(line, sizeof(line), "%u - %u of %u uniques",
			table->GetFirstVisibleRow() + 1, table->GetLastVisibleRow(),
			(unsigned int)results.size());
	} else {
		sprintf_s(line, sizeof(line), "%u unique%s", (unsigned int)results.size(),
			(results.size() == 1) ? "" : "s");
	}

	// What narrowed the list, after what it came to. A list short because a
	// condition is applied looks the same as one short because there is little
	// to show, and the rows saying so may well be put away.
	std::string named = conditions->DescribeConditions();
	return (named.length() > 0) ? (std::string(line) + " matching " + named) : line;
}

// Enter picks the first match rather than typing a newline.
void UniqueTab::OnSearchSubmitted() {
	table->SelectFirstRow();
}

unsigned int UniqueTab::GetMinWidth() {
	return table->GetMinXSize() + 2 * UI_CONTENT_MARGIN;
}

void UniqueTab::OnDraw() {
	if (!columnsSet)
		SetColumns();
	summary->Fit();

	// The catalogues are read on the thread that read the tables, which can
	// finish either before this tab exists or after it has drawn a frame.
	if (!catalogueLoaded && Catalogue::Loaded()) {
		catalogueLoaded = true;
		// Said from here on, and not while the catalogue is still to load.
		table->SetEmptyText("No uniques match");
		needsRefresh = true;
	}

	// Changed while this panel was behind another as readily as while it was
	// in front, the conditions belonging to the window rather than to a panel.
	if (conditionsRevision != conditions->GetRevision()) {
		conditionsRevision = conditions->GetRevision();
		table->SetScrollTop(0);
		needsRefresh = true;
	}

	if (shownGrouped != grouped) {
		shownGrouped = grouped;
		foldOnPush = true;
		table->SetScrollTop(0);
		needsRefresh = true;
	}

	if (needsRefresh) {
		// Suspended rather than cleared, so clearing the search restores the
		// user's folds. A condition narrows the table the same way a search
		// does, and a kind whose only match is folded away is a match the
		// player cannot see.
		table->SetFoldingSuspended(IsNarrowed());
		RunQuery();
		PushRows();
		needsRefresh = false;
	}

	// The mouse and the scroll position move on the input thread, so catch up here.
	UpdateSummary();
}

bool UniqueTab::OnKey(bool up, BYTE key) {
	return table->SelectKey(up, key);
}
