#include "MonsterTab.h"
#include <algorithm>
#include "../../BH.h"
#include "../../Common.h"
#include "../../StringUtil.h"
#include "../Forge/ForgeWindow.h"
#include "../Maphack/MonsterMarks.h"
#include "BestiaryText.h"
#include "BestiaryView.h"

using namespace Bestiary;
using namespace Drawing;
using BestiaryView::Page;

// The least a name is left before a further column is listed, which is about
// the longest name a super unique has.
#define MT_NAME_LEAST		140

// Between two columns of resistances, before a level or a life, and before the
// first resistance, which follows a life that fills its column.
#define MT_COLUMN_GAP		Tokens::Space::S
#define MT_FIGURE_GAP		Tokens::Space::M
#define MT_ELEMENTS_GAP		Tokens::Space::L

// The pane holds a picture and a few short tables, and the list beside it has
// more columns than a list of items, so the pane takes less of the panel.
#define MT_PANE_PERCENT		34
#define MT_PANE_LEAST		240
#define MT_PANE_MOST		300

// The widest a life and a level are written in the list.
#define MT_LIFE_SAMPLE		"00,000-00,000"
#define MT_LEVEL_SAMPLE		"00-00"

#define MT_PART_GAP			Tokens::Space::M

// The box the players in the game are chosen in, which is one figure and the
// arrow.
#define MT_PLAYERS_BOX		40

// An area under the level it is found at, in from the level.
#define MT_AREA_INDENT		Tokens::Space::M

namespace {

// How strong a monster is at one level, and the areas it is that strong in by
// their place in the book.
struct Strength {
	int level;
	Range life;
	std::vector<int> areas;
};

std::string Join(const std::vector<std::string>& words) {
	std::string joined;
	for (const std::string& word : words)
		joined += (joined.empty() ? "" : ", ") + word;
	return joined;
}

}	// namespace

MonsterTab::MonsterTab(UI* ui, unsigned int* difficulty, const bool* pictured) :
	UIPanel("Monsters", ui),
	difficulty(difficulty),
	shownDifficulty(*difficulty),
	players(1),
	shownPlayers(1),
	pictured(pictured),
	shownPictured(*pictured),
	shownCount(0),
	shownSummary(-1),
	loaded(false),
	needsRefresh(true),
	keepSelection(false),
	wanted(-1),
	columnsFor(0),
	withLife(false),
	withLevel(false) {

	summary = new CodexSummary(tab);
	summary->SetHint("Select a monster to view");
	summary->SetPaneShare(MT_PANE_PERCENT, MT_PANE_LEAST, MT_PANE_MOST);
	list = summary->GetList();
	list->SetGroupColor(Tokens::Text::Heading);
	summary->OfferRules([this](int row) {
		return row >= 0 && row < (int)rowMonsters.size() && rowMonsters[row] >= 0;
	}, [this](int row) {
		const Monster& monster = All().monsters[rowMonsters[row]];
		ForgeWindow* forge = (ForgeWindow*)BH::moduleManager->Get("forge");
		if (forge)
			forge->AddMonsterRule(MonsterMarks::RuleFor(monster.rows, monster.superUnique));
	});

	Flexhook* bar = summary->GetToolbar();
	BestiaryView::AddDifficulty(bar, difficulty);
	bar->AddSpace(0, 1);
	Texthook* label = bar->Add(new Texthook(bar->GetContent(), 0, 0, "Players"));
	label->SetColor(Tokens::Text::Label);
	bar->AddSpace(Tokens::Space::S);
	Combohook* count = bar->Add(new Combohook(bar->GetContent(), 0, 0, MT_PLAYERS_BOX, &players,
		BestiaryText::PlayerCounts()), Flexhook::Rule::Fixed(MT_PLAYERS_BOX));
	std::vector<unsigned int> counts;
	for (unsigned int each = 1; each <= (unsigned int)MostPlayers; each++)
		counts.push_back(each);
	count->SetOptionValues(counts);
}

void MonsterTab::SetLinks(std::function<void(int)> monster, std::function<void(int)> area) {
	toMonster = monster;
	toArea = area;
}

std::vector<ChatCommand> MonsterTab::GetCommands() {
	return { { "monster", { "monsters" }, "<search>", "Opens the Monsters tab" } };
}

void MonsterTab::Open(int monster) {
	wanted = monster;
}

void MonsterTab::FitColumns() {
	const unsigned int width = list->GetXSize();
	if (width == 0 || width == columnsFor)
		return;
	const bool first = columnsFor == 0;
	columnsFor = width;

	const unsigned int element = BestiaryView::ResistColumnWidth();
	const unsigned int life = (std::max)(BestiaryView::TextWidth("Life"),
		BestiaryView::TextWidth(MT_LIFE_SAMPLE));
	const unsigned int level = (std::max)(BestiaryView::TextWidth("Level"),
		BestiaryView::TextWidth(MT_LEVEL_SAMPLE));

	const unsigned int frame = list->GetWidthFor(0);
	const unsigned int room = width > frame ? width - frame : 0;
	const unsigned int least = MT_NAME_LEAST + MT_ELEMENTS_GAP + ElementCount * element +
		(ElementCount - 1) * MT_COLUMN_GAP;
	const bool lifeFits = room >= least + life + MT_FIGURE_GAP;
	const bool levelFits = lifeFits && room >= least + life + level + 2 * MT_FIGURE_GAP;
	if (!first && lifeFits == withLife && levelFits == withLevel)
		return;
	withLife = lifeFits;
	withLevel = levelFits;

	std::vector<ListColumn> columns;
	columns.push_back(ListColumn("Name", 0, 1, 0, Tokens::Text::Body, Tokens::Text::Selected));
	if (withLevel)
		columns.push_back(ListColumn("Level", level, 0, MT_FIGURE_GAP, Tokens::Text::Value));
	if (withLife)
		columns.push_back(ListColumn("Life", life, 0, MT_FIGURE_GAP, Tokens::Text::Body));
	for (int each = 0; each < ElementCount; each++)
		columns.push_back(BestiaryView::ElementColumn((Element)each, element,
			each == 0 ? MT_ELEMENTS_GAP : MT_COLUMN_GAP));
	list->SetColumns(columns);
	needsRefresh = true;
	keepSelection = true;
}

void MonsterTab::PushRows() {
	const Book& book = All();
	const Difficulty at = (Difficulty)shownDifficulty;
	const int kept = keepSelection && list->GetSelectedRow() >= 0 &&
		list->GetSelectedRow() < (int)rowMonsters.size() ? rowMonsters[list->GetSelectedRow()] : -1;
	keepSelection = false;

	std::vector<ListRow> rows;
	rowMonsters.clear();
	shownCount = 0;

	int kind = -1;
	for (size_t place = 0; place < book.monsters.size(); place++) {
		const Monster& monster = book.monsters[place];
		if (!BestiaryText::Listed(monster, at))
			continue;
		if (!search.empty() && monster.search.find(search) == std::string::npos)
			continue;

		// The book lists the monsters kind by kind.
		if (monster.kind != kind) {
			kind = monster.kind;
			rows.push_back(ListRow({ BestiaryView::KindHeadings[kind] }, true));
			rowMonsters.push_back(-1);
		}

		const Form& form = monster.forms[at];
		ListRow row;
		row.cells.push_back(monster.name);
		row.colors.push_back(BestiaryView::NameColor(monster));
		if (withLevel) {
			row.cells.push_back(BestiaryText::Figures(form.level));
			row.colors.push_back(Disabled);
		}
		if (withLife) {
			row.cells.push_back(BestiaryText::BriefFigures(LifeWith(form.life, shownPlayers)));
			row.colors.push_back(Disabled);
		}
		for (int each = 0; each < ElementCount; each++) {
			BestiaryView::Cell cell = BestiaryView::ResistCell(form.resists[each], (Element)each);
			row.cells.push_back(cell.text);
			row.colors.push_back(cell.color);
		}
		rows.push_back(row);
		rowMonsters.push_back((int)place);
		shownCount++;
	}

	list->SetRows(rows);	// also clears the selection
	shownSummary = -1;

	int row = RowOf(kept);
	if (row >= 0)
		list->SetSelectedRow(row);
}

int MonsterTab::RowOf(int monster) {
	if (monster < 0)
		return -1;
	for (size_t row = 0; row < rowMonsters.size(); row++) {
		if (rowMonsters[row] == monster)
			return (int)row;
	}
	return -1;
}

// Before the rows are pushed, so the difficulty a link moved is the one they
// are pushed for.
void MonsterTab::OpenWanted() {
	const int monster = wanted.exchange(-1);
	const Book& book = All();
	if (monster < 0 || monster >= (int)book.monsters.size())
		return;

	if (!BestiaryText::Listed(book.monsters[monster], (Difficulty)*difficulty)) {
		for (unsigned int each = 0; each < DifficultyCount; each++) {
			if (BestiaryText::Listed(book.monsters[monster], (Difficulty)each)) {
				*difficulty = each;
				break;
			}
		}
	}
	shownDifficulty = *difficulty;
	list->SetFoldingSuspended(!search.empty());
	PushRows();
	needsRefresh = false;

	int row = RowOf(monster);
	if (row >= 0) {
		BestiaryView::Reveal(list, row);
		pointer.Rest();
	}
}

std::vector<TooltipLine> MonsterTab::Lines(int place) {
	const Book& book = All();
	const Monster& monster = book.monsters[place];
	const Difficulty at = (Difficulty)shownDifficulty;
	const Form& form = monster.forms[at];

	std::vector<TooltipLine> lines;
	lines.push_back(TooltipLine(monster.name, BestiaryView::NameColor(monster)));
	lines.push_back(TooltipLine(BestiaryText::KindLine(monster), Tokens::Text::Muted));
	if (monster.variantOf >= 0)
		lines.push_back(TooltipLine("Variant of " + book.monsters[monster.variantOf].name,
			Tokens::Text::Muted));
	if (!monster.modifiers.empty())
		lines.push_back(TooltipLine(Join(monster.modifiers), Blue));
	const std::string random = BestiaryText::RandomModifiers(monster, at);
	if (!random.empty())
		lines.push_back(TooltipLine(random, Tokens::Text::Muted));

	lines.push_back(TooltipLine(""));
	lines.push_back(TooltipLine("Level " + BestiaryText::Figures(form.level)));
	lines.push_back(TooltipLine("Life " + BestiaryText::Figures(LifeWith(form.life, shownPlayers))));
	for (const BestiaryText::Fact& fact : BestiaryText::Attacks(monster, at, shownPlayers))
		lines.push_back(TooltipLine(fact.label + " " + fact.value));
	lines.push_back(TooltipLine("Experience " +
		BestiaryText::Figures(ExperienceWith(form.experience, shownPlayers))));
	lines.push_back(TooltipLine(""));
	for (int each = 0; each < ElementCount; each++) {
		BestiaryView::Cell cell = BestiaryView::ResistCell(form.resists[each], (Element)each);
		lines.push_back(TooltipLine(std::string(ElementNames[each]) + " " + cell.text, cell.color));
	}

	if (!form.found.empty()) {
		lines.push_back(TooltipLine(""));
		lines.push_back(TooltipLine("Found in", Tokens::Text::Label));
		for (const Sighting& sighting : form.found)
			lines.push_back(TooltipLine(book.areas[sighting.area].name));
	}
	return lines;
}

void MonsterTab::FillPane(Scrollhook* pane, unsigned int width, int place) {
	const Book& book = All();
	const Monster& monster = book.monsters[place];
	const Difficulty at = (Difficulty)shownDifficulty;
	const Form& form = monster.forms[at];

	Page page(pane, width);
	if (shownPictured)
		page.Picture(monster.look);
	page.Centred(monster.name, BestiaryView::NameColor(monster));
	page.Centred(BestiaryText::KindLine(monster), Tokens::Text::Muted);
	if (monster.variantOf >= 0) {
		const int base = monster.variantOf;
		page.CentredLink("Variant of ", book.monsters[base].name, [this, base]() {
			if (toMonster)
				toMonster(base);
		});
	}
	if (!monster.modifiers.empty())
		page.Centred(Join(monster.modifiers), Blue);
	const std::string random = BestiaryText::RandomModifiers(monster, at);
	if (!random.empty())
		page.Centred(random, Tokens::Text::Muted);

	page.Gap(MT_PART_GAP);
	page.Fact("Level", BestiaryText::Figures(form.level));
	page.Fact("Life", BestiaryText::Figures(LifeWith(form.life, shownPlayers)));
	for (const BestiaryText::Fact& fact : BestiaryText::Attacks(monster, at, shownPlayers))
		page.Fact(fact.label, fact.value);
	page.Fact("Experience", BestiaryText::Figures(ExperienceWith(form.experience, shownPlayers)));

	page.Gap(MT_PART_GAP);
	page.ResistFacts(form.resists);

	if (form.found.empty())
		return;

	// A monster is as strong in one area as in any other of that level, so the
	// areas are listed under each level it is found at, lowest first, and an
	// area's name has the whole width of the pane. Where it is as strong
	// everywhere, the level and the life above have said so already.
	std::vector<Strength> strengths;
	for (const Sighting& sighting : form.found) {
		std::vector<Strength>::iterator at = std::find_if(strengths.begin(), strengths.end(),
			[&sighting](const Strength& each) {
				return each.level == sighting.level && each.life == sighting.life;
			});
		if (at == strengths.end()) {
			strengths.push_back(Strength{ sighting.level, sighting.life, {} });
			at = strengths.end() - 1;
		}
		at->areas.push_back(sighting.area);
	}
	std::stable_sort(strengths.begin(), strengths.end(),
		[](const Strength& one, const Strength& other) { return one.level < other.level; });
	const bool varies = strengths.size() > 1;
	const unsigned int indent = varies ? MT_AREA_INDENT : 0;

	page.Gap(MT_PART_GAP);
	unsigned int row = page.Row();
	page.Left(row, 0, "Found in", Tokens::Text::Label);
	if (varies)
		page.Right(row, width, "Life", Tokens::Text::Label);
	for (const Strength& strength : strengths) {
		if (varies) {
			row = page.Row();
			page.Left(row, 0, "Level " + std::to_string(strength.level), Tokens::Text::Value);
			page.Right(row, width, BestiaryText::Figures(LifeWith(strength.life, shownPlayers)),
				Tokens::Text::Body);
		}
		for (int area : strength.areas) {
			page.Link(page.Row(), indent, book.areas[area].name,
				width > indent ? width - indent : 0, [this, area]() {
					if (toArea)
						toArea(area);
				});
		}
	}
}

// Follows the mouse while it is on a row and otherwise the selection, so the
// pane the pointer reaches is always the selected row's. A row a link has just
// chosen is described whatever the pointer is over, until the pointer moves.
void MonsterTab::UpdateSummary() {
	int row = list->GetSelectedRow();
	if (!pointer.IsResting()) {
		const int hovered = list->GetHoveredRow();
		if (hovered >= 0)
			row = hovered;
	}

	bool describable = IsActive() && row >= 0 && row < (int)rowMonsters.size() &&
		rowMonsters[row] >= 0;
	if (!describable) {
		summary->Hide();
		shownSummary = -1;
		return;
	}

	if (row != shownSummary) {
		const int monster = rowMonsters[row];
		summary->SetContent(Lines(monster), [this, monster](Scrollhook* pane, unsigned int width) {
			FillPane(pane, width, monster);
		});
		shownSummary = row;
	}

	summary->Show(row);
}

void MonsterTab::Search(const std::string& text) {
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

void MonsterTab::OnClose() {
	summary->Hide();
	shownSummary = -1;
	Search("");
}

std::string MonsterTab::GetSearchPlaceholder() {
	return "Search by monster name, kind or type";
}

std::string MonsterTab::GetStatus() {
	if (!loaded)
		return "Waiting for game data to finish loading...";
	if (shownCount == 0)
		return search.empty() ? "No monsters" : ("No monsters match \"" + search + "\"");

	char line[64];
	sprintf_s(line, sizeof(line), "%u monster%s in %s", shownCount, (shownCount == 1) ? "" : "s",
		DifficultyNames[shownDifficulty]);
	if (shownPlayers > 1)
		return std::string(line) + " with " + std::to_string(shownPlayers) + " players";
	return line;
}

// Row 0 is a heading, so enter takes the first row holding a monster.
void MonsterTab::OnSearchSubmitted() {
	for (unsigned int row = 0; row < rowMonsters.size(); row++) {
		if (rowMonsters[row] >= 0) {
			list->SetSelectedRow((int)row);
			break;
		}
	}
}

void MonsterTab::OnDraw() {
	summary->Fit();

	// The book is put together the first time it is asked for once the game's
	// tables and strings are both in, which can be after this tab has drawn.
	if (!loaded) {
		loaded = !All().monsters.empty();
		if (!loaded)
			return;
		needsRefresh = true;
	}

	FitColumns();
	if (shownDifficulty != *difficulty) {
		shownDifficulty = *difficulty;
		needsRefresh = true;
		keepSelection = true;
	}

	if (shownPlayers != players) {
		shownPlayers = players;
		needsRefresh = true;
		keepSelection = true;
	}

	if (shownPictured != *pictured) {
		shownPictured = *pictured;
		shownSummary = -1;
	}

	if (wanted >= 0)
		OpenWanted();

	if (needsRefresh) {
		// Suspended rather than cleared, so clearing the search restores the
		// folds.
		list->SetFoldingSuspended(!search.empty());
		PushRows();
		needsRefresh = false;
	}

	// The mouse and the selection move on the input thread, so catch up here.
	UpdateSummary();
}

bool MonsterTab::OnKey(bool up, BYTE key) {
	return BestiaryView::ListKey(list, up, key);
}
