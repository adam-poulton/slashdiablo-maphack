#include "AffixTab.h"
#include <algorithm>
#include "../../Catalogue/AffixCatalogue.h"
#include "../../Common.h"
#include "../../StringUtil.h"

using namespace Drawing;

// Between the toolbar and the table's headings.
#define AT_TOOLBAR_GAP		Tokens::Space::S

// The least the two columns of words wrap in. What the window has past the
// other columns is shared between them evenly: a list of bases is the longer of
// the two as often as what an affix grants is.
#define AT_TYPES_LEAST		155
#define AT_GRANTS_LEAST		155
#define AT_WORDS_WEIGHT		1

// The kinds of base the box lists before it scrolls.
#define AT_TYPES_SHOWN		14

// The order the columns stand in.
enum { ColumnName, ColumnTypes, ColumnGrants, ColumnMagicOnly, ColumnLevel };

AffixTab::AffixTab(UI* ui) :
	UIPanel("Affixes", ui),
	kind(AffixRows::Both),
	shownKind(AffixRows::Both),
	shownCount(0),
	loaded(false),
	needsRefresh(true) {
	typedef Flexhook::Rule Rule;

	root = new Flexhook(tab, Flexhook::Column);
	root->SetPadding(UI_CONTENT_MARGIN, 0, UI_CONTENT_MARGIN, FOOTER_RULE_CLEARANCE);
	root->SetAlign(Flex::AlignStretch);

	Flexhook* bar = root->Add(new Flexhook(root->GetContent(), Flexhook::Row),
		Rule::Fixed(Tokens::Size::Control + AT_TOOLBAR_GAP));
	bar->SetPadding(0, 0, 0, AT_TOOLBAR_GAP);
	bar->SetAlign(Flex::AlignCenter);
	std::vector<std::string> kinds(AffixRows::KindNames, AffixRows::KindNames + AffixRows::KindCount);
	bar->Add(new Segmentedhook(bar->GetContent(), 0, 0, &kind, kinds));
	bar->AddSpace(Tokens::Space::M);
	types = bar->Add(new MultiCombohook(bar->GetContent(), 0, 0, 0, std::vector<std::string>(),
		"Any base type"));
	types->SetMaxVisible(AT_TYPES_SHOWN);

	table = root->Add(new Tablehook(root->GetContent(), 0, 0, 0, 0), Rule::Grow());
}

std::vector<ChatCommand> AffixTab::GetCommands() {
	return { { "affix", { "affixes" }, "<search>", "Opens the Affixes tab" } };
}

void AffixTab::PushRows() {
	std::vector<std::string> chosen;
	for (unsigned int type : shownTypes)
		chosen.push_back(typeNames[type]);

	std::vector<TableRow> listed;
	for (unsigned int place : AffixRows::Matching(rows, shownKind, search, chosen)) {
		const Catalogue::Source& source = *rows[place].source;

		// What only a class can carry is said under the bases, being one more
		// thing about where the affix rolls.
		std::vector<std::string> types;
		types.push_back(source.itemType);
		types.insert(types.end(), source.notes.begin(), source.notes.end());

		TableRow row(ColumnLevel + 1);
		row[ColumnName] = TableCell(source.name).Colored(RarityColor(source.rarity));
		row[ColumnTypes] = TableCell(types);
		row[ColumnGrants] = TableCell(source.lines);
		// Numbered so that the column sorts both ways: the ticked rows first,
		// and then last.
		row[ColumnMagicOnly] = source.magicOnly ?
			TableCell("Magic only").Marked(Icons::Check).Numbered(0) : TableCell().Numbered(1);
		row[ColumnLevel] = TableCell(AffixRows::LevelText(source)).Numbered(source.level);
		listed.push_back(row);
	}
	shownCount = (unsigned int)listed.size();
	table->SetRows(listed);
}

void AffixTab::Search(const std::string& text) {
	const std::string asked = ToLower(Trim(text));
	if (asked == search)
		return;
	search = asked;
	table->SetScrollTop(0);
	needsRefresh = true;
}

// The table is next opened as it was first: unsearched, on every kind of base,
// and in the order the game's tables list the affixes.
void AffixTab::OnClose() {
	Search("");
	types->ClearChosen();
	table->SetSort(TableRows::Sort());
}

std::string AffixTab::GetSearchPlaceholder() {
	return "Search by affix name, what it grants or a base it rolls on";
}

std::string AffixTab::GetStatus() {
	if (!loaded)
		return "Waiting for game data to finish loading...";

	static const char* const one[AffixRows::KindCount] = { "affix", "prefix", "suffix" };
	static const char* const many[AffixRows::KindCount] = { "affixes", "prefixes", "suffixes" };
	if (shownCount == 0) {
		const std::string none = std::string("No ") + many[shownKind];
		if (!search.empty())
			return none + " match \"" + search + "\"";
		return shownTypes.empty() ? none : (none + " roll on the bases chosen");
	}
	return std::to_string(shownCount) + " " + (shownCount == 1 ? one : many)[shownKind];
}

unsigned int AffixTab::GetMinWidth() {
	return table->GetMinXSize() + 2 * UI_CONTENT_MARGIN;
}

void AffixTab::OnDraw() {
	root->Resize(tab->GetXSize(), tab->GetYSize());

	// The catalogue reads its tables the first time it is asked once the game's
	// tables and strings are both in, which can be after this tab has drawn.
	if (!loaded) {
		if (!AffixCatalogue::Loaded())
			return;
		rows = AffixRows::Every(AffixCatalogue::Prefixes(), AffixCatalogue::Suffixes());

		// A name and a level are never cut or wrapped, so their columns are as
		// wide as the widest of every affix, whichever of them a search leaves:
		// the columns stay where they are as the rows change.
		unsigned int name = 0, level = 0;
		for (const AffixRows::Row& row : rows) {
			name = (std::max)(name, Tablehook::WidthOf(row.source->name));
			level = (std::max)(level, Tablehook::WidthOf(AffixRows::LevelText(*row.source)));
		}

		// Set here rather than as the panel is built, since text is measured.
		std::vector<TableColumn> columns(ColumnLevel + 1, TableColumn("", 0));
		columns[ColumnName] = TableColumn("Name", name).Sorting();
		columns[ColumnTypes] = TableColumn("Rolls on", AT_TYPES_LEAST, AT_WORDS_WEIGHT).Sorting().Wrapping();
		columns[ColumnGrants] = TableColumn("Grants", AT_GRANTS_LEAST, AT_WORDS_WEIGHT).Wrapping();
		columns[ColumnMagicOnly] = TableColumn("Magic only", 0).Aligned(Center).Sorting();
		columns[ColumnLevel] = TableColumn("Level", level, 0, Tokens::Text::Value).Aligned(Right).Sorting();
		table->SetColumns(columns);
		// Said from here on, and not while the catalogue is still to load.
		table->SetEmptyText("No affixes match");

		typeNames = AffixRows::BaseTypes(rows);
		types->SetOptions(typeNames);

		loaded = true;
		needsRefresh = true;
	}

	if (shownKind != kind) {
		shownKind = kind;
		table->SetScrollTop(0);
		needsRefresh = true;
	}

	const std::vector<unsigned int> chosen = types->GetChosen();
	if (shownTypes != chosen) {
		shownTypes = chosen;
		table->SetScrollTop(0);
		needsRefresh = true;
	}

	if (needsRefresh) {
		PushRows();
		needsRefresh = false;
	}
}

bool AffixTab::OnKey(bool up, BYTE key) {
	return table->ScrollKey(up, key);
}
