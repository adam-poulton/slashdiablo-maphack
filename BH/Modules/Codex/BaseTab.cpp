#include "BaseTab.h"
#include <algorithm>
#include "../../BH.h"
#include "../../Catalogue/BaseItemCatalogue.h"
#include "../../Catalogue/Catalogues.h"
#include "../../Common.h"
#include "../../ItemDescription.h"
#include "../../StringUtil.h"
#include "CodexCells.h"

using namespace Drawing;

// The least a name is left, which is about the longest a base has. One too long
// for what it gets goes on to a second line.
#define BT_NAME_LEAST		100
#define BT_NAME_WEIGHT		1

// A base's description is its picture and a few lines of figures, and the table
// beside it has more columns than a table of made items, so the pane takes less
// of the panel.
#define BT_PANE_PERCENT		34
#define BT_PANE_LEAST		240
#define BT_PANE_MOST		300

enum { ColumnName, ColumnTier, ColumnLevel, ColumnStrength, ColumnDexterity, ColumnSockets, ColumnCount };

// The tiers there are to choose between, after the option that is all of them.
static const ItemDescription::Tier kTiers[] = { ItemDescription::TierNormal,
	ItemDescription::TierExceptional, ItemDescription::TierElite };
#define BT_EVERY_TIER		0
#define BT_EVERY_TIER_TEXT	"All"

BaseTab::BaseTab(UI* ui) : UIPanel("Bases", ui),
	tier(BT_EVERY_TIER),
	shownTier(BT_EVERY_TIER),
	shownTypes(0),
	foldOnPush(true),
	shownSummary(-1),
	catalogueLoaded(false),
	columnsSet(false),
	needsRefresh(true) {

	summary = new CodexSummary(tab, CodexSummary::InTable);
	summary->SetPaneShare(BT_PANE_PERCENT, BT_PANE_LEAST, BT_PANE_MOST);
	table = summary->GetTable();

	std::vector<std::string> options(1, BT_EVERY_TIER_TEXT);
	for (ItemDescription::Tier each : kTiers)
		options.push_back(ItemDescription::TierName(each));
	Flexhook* bar = summary->GetToolbar();
	tiers = bar->Add(new Segmentedhook(bar->GetContent(), 0, 0, &tier, options));

	summary->OfferItemRules([this](int row) {
		return row >= 0 && row < (int)results.size() ? results[row].entry->source : NULL;
	}, BaseItemCatalogue::Sources);
}

std::vector<ChatCommand> BaseTab::GetCommands() {
	return { { "base", { "bases" }, "<search>", "Opens the Bases tab" } };
}

// Measures text, so on the first draw rather than as the panel is built. A tier
// is never cut, so its column is as wide as the longest of the three.
void BaseTab::SetColumns() {
	unsigned int widest = 0;
	for (ItemDescription::Tier each : kTiers)
		widest = (std::max)(widest, Tablehook::WidthOf(ItemDescription::TierName(each)));

	std::vector<TableColumn> columns(ColumnCount, TableColumn("", 0));
	// A base is a plain item, which the game draws white.
	columns[ColumnName] = TableColumn("Name", BT_NAME_LEAST, BT_NAME_WEIGHT).Sorting().Wrapping();
	columns[ColumnTier] = TableColumn("Tier", widest, 0, Tokens::Text::Muted).Sorting();
	columns[ColumnLevel] = CodexCells::FigureColumn("Level");
	columns[ColumnStrength] = CodexCells::FigureColumn("Str");
	columns[ColumnDexterity] = CodexCells::FigureColumn("Dex");
	columns[ColumnSockets] = CodexCells::FigureColumn("Sockets");
	table->SetColumns(columns);
	columnsSet = true;
}

// One text criterion, scoped to the bases. An empty search is carried by every
// source, which is what shows the whole list. The tier is taken off the answer
// and not asked of the index, whose text also finds a tier in a base's name.
void BaseTab::RunQuery() {
	StatIndex::Query query;
	query.kind = BaseItemCatalogue::Kind;
	query.criteria.push_back(StatIndex::Criterion::OnText(search));
	results = StatIndex::Find(query);

	shownTier = tier;
	if (shownTier == BT_EVERY_TIER)
		return;
	const ItemDescription::Tier wanted = kTiers[shownTier - 1];
	results.erase(std::remove_if(results.begin(), results.end(), [wanted](const StatIndex::Result& result) {
		return result.entry->source->tier != wanted;
	}), results.end());
}

// The sections are read off the rows rather than the data, so a search that
// cuts a type's first base still names the type over whichever is now first.
void BaseTab::PushRows() {
	std::vector<TableRow> rows;
	std::vector<std::string> types;
	rows.reserve(results.size());
	for (const StatIndex::Result& result : results) {
		const Catalogue::Source& source = *result.entry->source;
		const ItemDescription::Base* base = ItemDescription::FindBase(source.baseCode);

		TableRow row(ColumnCount);
		row[ColumnName] = TableCell(source.name);
		// Numbered so that the column sorts the tiers as they are built up, and
		// not by how they are spelled.
		row[ColumnTier] = TableCell(ItemDescription::TierName(source.tier)).Numbered((int)source.tier);
		row[ColumnLevel] = CodexCells::Figure(source.requiredLevel);
		if (base) {
			row[ColumnStrength] = CodexCells::Figure(base->requirements.strength.high);
			row[ColumnDexterity] = CodexCells::Figure(base->requirements.dexterity.high);
			row[ColumnSockets] = CodexCells::Figure(base->maxSockets);
		}
		rows.push_back(row);
		types.push_back(source.itemType);
	}

	const std::vector<TableSection> sections = TableRows::Runs(types);
	shownTypes = (unsigned int)sections.size();
	table->SetRows(rows, sections);	// also lets go of the row picked

	// Not on open, which is usually before the game data has loaded, and not on a
	// filtered table, which would leave every type it did not match unfolded.
	if (foldOnPush && search.empty() && !rows.empty()) {
		table->FoldAll();
		foldOnPush = false;
	}
	shownSummary = -1;
}

// ItemDescription orders and spaces the panel the way the game describes an
// item; the tab only says what goes in it.
std::vector<TooltipLine> BaseTab::BuildSummaryLines(const Catalogue::Source& source) {
	ItemDescription::Description base;
	base.AddBase(source.baseCode, White);
	base.AddTitle(ItemDescription::TierName(source.tier) + " " + source.itemType, Grey);
	base.AddBaseLimits(source.baseCode);
	return ItemDescription::Build(base);
}

// Follows the mouse, falling back to the selection. Rebuilt only when the row
// changes, since the mouse sits on one row for many frames.
void BaseTab::UpdateSummary() {
	int row = table->GetHoveredRow();
	if (row < 0)
		row = table->GetSelectedRow();

	// A heading describes nothing: it is only the name of the type below it.
	if (!IsActive() || row < 0 || row >= (int)results.size()) {
		summary->Hide();
		shownSummary = -1;
		return;
	}

	if (row != shownSummary) {
		const Catalogue::Source& source = *results[row].entry->source;
		summary->SetLines(BuildSummaryLines(source), source.picture);
		shownSummary = row;
	}

	summary->Show(row);
}

void BaseTab::Search(const std::string& text) {
	search = ToLower(Trim(text));
	table->SetScrollTop(0);
	needsRefresh = true;
}

// The table is next opened as it was first: unsearched, with every type folded
// and its bases in order of tier and level.
void BaseTab::OnClose() {
	summary->Hide();
	shownSummary = -1;
	foldOnPush = true;
	table->SetSort(TableRows::Sort());
	Search("");
}

// The hint the window's search box shows while this panel is in front.
std::string BaseTab::GetSearchPlaceholder() {
	return "Search by base item name, item type or tier";
}

// Counted in items and types rather than lines: the table has headings among
// its items, so a range of line numbers would be one the user cannot check.
std::string BaseTab::GetStatus() {
	if (!catalogueLoaded)
		return "Waiting for game data to finish loading...";
	if (results.empty() && search.empty())
		return "No base items";
	if (results.empty())
		return "No base items match \"" + search + "\"";

	char line[64];
	sprintf_s(line, sizeof(line), "%u base item%s in %u type%s",
		(unsigned int)results.size(), (results.size() == 1) ? "" : "s",
		shownTypes, (shownTypes == 1) ? "" : "s");
	return line;
}

// Enter picks the first match rather than typing a newline.
void BaseTab::OnSearchSubmitted() {
	table->SelectFirstRow();
}

unsigned int BaseTab::GetMinWidth() {
	return (std::max)(table->GetMinXSize(), tiers->GetXSize()) + 2 * UI_CONTENT_MARGIN;
}

void BaseTab::OnDraw() {
	if (!columnsSet)
		SetColumns();
	summary->Fit();

	// The catalogues are read on the thread that read the tables, which can
	// finish either before this tab exists or after it has drawn a frame.
	if (!catalogueLoaded && Catalogue::Loaded()) {
		catalogueLoaded = true;
		// Said from here on, and not while the catalogue is still to load.
		table->SetEmptyText("No base items match");
		needsRefresh = true;
	}

	if (shownTier != tier) {
		table->SetScrollTop(0);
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

bool BaseTab::OnKey(bool up, BYTE key) {
	return table->SelectKey(up, key);
}
