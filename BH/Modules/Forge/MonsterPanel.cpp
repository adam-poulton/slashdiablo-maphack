#include "MonsterPanel.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include "ForgeFile.h"
#include "../Maphack/MonsterNames.h"
#include "../../BH.h"
#include "../../StringUtil.h"
#include "../../Drawing/Atoms/Texthook/Texthook.h"
#include "../../Drawing/Molecules/Checkhook/Checkhook.h"
#include "../../Drawing/Molecules/Combohook/Combohook.h"
#include "../../Drawing/Molecules/Inputhook/Inputhook.h"
#include "../../Drawing/Organisms/Listhook/Listhook.h"
#include "../../Drawing/Organisms/Popups.h"

using namespace Drawing;
using namespace MonsterMarks;

// The least the list is shown in: the ranks under their caption, the rules'
// caption and two of them. With more it scrolls.
#define MP_LIST_MIN_HEIGHT	(2 * MM_CAPTION_HEIGHT + 6 * MM_ROW_HEIGHT)

// Under the list: what adds a rule, clear of the last row and of the foot of
// the tab.
#define MP_FOOTER_GAP		Tokens::Space::S
#define MP_FOOTER_FOOT		Tokens::Space::XXS
#define MP_ADD_INSET		2

// Between a rule's name and how it draws, and between that and what it matches;
// and the rows of a rule's editor beside those of its look where none goes next to
// another: its name, what heads each part, and what it matches.
#define MP_NAME_GAP			Tokens::Space::XS
#define MP_SECTION_GAP		Tokens::Space::M
#define MP_FORM_ROWS		8

// The least a box that names things is laid out at, and what sits between the
// ticks of a row of them and either side of the word between the level boxes.
#define MP_INPUT_MIN		140
#define MP_RANK_GAP			Tokens::Space::L
#define MP_LEVEL_GAP		Tokens::Space::S
#define MP_LEVEL_DIGITS		3

// Kept between the longest modifier's name and the arrow of the box it is in.
#define MP_ARROW_ROOM		6

// How many monsters the list under their box shows before it scrolls, how far
// under the box it hangs, clear of the panel it draws itself on, and how much
// taller than its text a row is, so one tick box does not sit against the next.
#define MP_PICKER_ROWS		9
#define MP_PICKER_DROP		5
#define MP_PICKER_PADDING	6

#define MP_MARKERS_CAPTION		"By rank"
#define MP_RULES_CAPTION	"Rules"
#define MP_RULES_HELP \
	"Rules apply top to bottom and add up: each changes only what it sets. " \
	"If two set the same thing, the lower one wins."

// The editor writes what a rule does to the line as the place it holds in
// its own list, into the rule's line change, so the two have to be the same
// list.
static_assert((int)MapIconOverride::LineUnchanged == (int)LineUnchanged &&
	(int)MapIconOverride::LineOff == (int)LineOff &&
	(int)MapIconOverride::LineOn == (int)LineOn,
	"the editor's line choices are the rule's line changes");

static Texthook* Action(HookGroup* group, const char* text, std::function<void()> clicked) {
	Texthook* action = new Texthook(group, 0, 0, text);
	action->SetColor(Tokens::Text::Action);
	action->SetHoverColor(Tokens::Text::ActionHover);
	action->SetOnClick(clicked);
	return action;
}

static Inputhook* Box(HookGroup* group, unsigned int width, const char* placeholder) {
	Inputhook* box = new Inputhook(group, 0, 0, width, "");
	box->SetCompact(true);
	box->SetPlaceholder(placeholder);
	// Grey is what a box's hint is drawn in, so what is in the box is drawn
	// brighter than that whether or not it is being typed in.
	box->SetColor(Tokens::Text::Value);
	return box;
}

// A level as typed: digits, and no more of them than a level has. Whatever else
// was typed is taken back out of the box.
static unsigned int ReadLevel(Inputhook* box) {
	std::string text = box->GetText(), digits;
	for (char c : text)
		if (std::isdigit((unsigned char)c) && digits.size() < MP_LEVEL_DIGITS)
			digits += c;
	if (digits != text)
		box->SetText("%s", digits.c_str());
	return (unsigned int)std::atoi(digits.c_str());
}

static void WriteLevel(Inputhook* box, unsigned int level) {
	if (level > 0)
		box->SetText("%u", level);
	else
		box->Clear();
}

MonsterPanel::MonsterPanel(UI* ui, std::string name, Settings::Section section,
		RuleList* rules) :
		MarkerPanel(ui, name, section), rules(rules), seenRevision(0), modelStamp(1),
		built(false), editingIndex(-1), modifierIndex(0), labelsStamp(0), labelsNames(0),
		form(NULL), nameBox(NULL), monstersBox(NULL), modifierBox(NULL),
		minBox(NULL), toLabel(NULL), maxBox(NULL), editor(NULL), addAction(NULL),
		picker(NULL), pickerOpen(false), summaryHerd(false),
		summaryNames(0), summaryRoom(0), wantAdd(false),
		removeConfirmed(-1), rankWidth(0), difficultyWidth(0), modifierWidth(0),
		levelWidth(0), conditionsWidth(0) {
	for (int i = 0; i < RankCount; i++) {
		rank[i] = true;
		rankChecks[i] = NULL;
	}
	for (int i = 0; i < DifficultyCount; i++) {
		difficulty[i] = true;
		difficultyChecks[i] = NULL;
	}
	model = rules->Get();
	seenRevision = rules->Revision();
}

// Built as the panel first draws with its markers in, which is on the thread
// that can measure text, and after the markers' own editors, so the list of
// monsters is the last thing here and is drawn over everything else.
void MonsterPanel::BuildControls() {
	built = true;
	list->SetHasMenus(true);
	typedef Flexhook::Rule Rule;

	form = DetailColumn()->Add(new Flexhook(DetailColumn()->GetContent(), Flexhook::Column), Rule::Grow());
	form->SetActive(false);

	// A box that names things takes what its row has past the labels' column.
	Flexhook* row = AddFormRow(form, "Name");
	nameBox = row->Add(Box(row->GetContent(), MP_INPUT_MIN, ""), Rule::Grow());
	nameBox->SetSelectOnFocus(true);

	form->AddSpace(MP_NAME_GAP);
	Flexhook* look = AddSection(form, "Look", &lookFold);
	editor = look->Add(new MapIconhook(look->GetContent(), 0, 0, &editing.style, MarkerOptions(0),
		MapIconOverride(&editing.setsIcon, &editing.line, &editingBase)));
	form->AddSpace(MP_SECTION_GAP);
	Flexhook* matches = AddSection(form, "Matches", &matchFold);

	row = AddFormRow(matches, "Monsters");
	monstersBox = row->Add(Box(row->GetContent(), MP_INPUT_MIN, "Any monster"), Rule::Grow());
	// What it shows at rest is what was picked, not something to search for.
	monstersBox->SetClearOnFocus(true);

	Flexhook* pair = AddPairRow(matches);
	row = AddField(pair, "Rank");
	fields.Add(pair, row);
	rankWidth = 0;
	for (int i = 0; i < RankCount; i++) {
		if (i > 0)
			row->AddSpace(MP_RANK_GAP);
		rankChecks[i] = row->Add(new Checkhook(row->GetContent(), 0, 0, &rank[i],
			RankLabel((Rank)i)));
		rankChecks[i]->SetTextColor(Tokens::Text::Action);
		rankChecks[i]->SetHoverColor(Tokens::Text::ActionHover);
		rankWidth += rankChecks[i]->GetXSize() + (i > 0 ? MP_RANK_GAP : 0);
	}

	row = AddField(pair, "Difficulty");
	fields.Add(pair, row);
	difficultyWidth = 0;
	for (int i = 0; i < DifficultyCount; i++) {
		if (i > 0)
			row->AddSpace(MP_RANK_GAP);
		difficultyChecks[i] = row->Add(new Checkhook(row->GetContent(), 0, 0, &difficulty[i],
			DifficultyLabel((Difficulty)i)));
		difficultyChecks[i]->SetTextColor(Tokens::Text::Action);
		difficultyChecks[i]->SetHoverColor(Tokens::Text::ActionHover);
		difficultyWidth += difficultyChecks[i]->GetXSize() + (i > 0 ? MP_RANK_GAP : 0);
	}

	pair = AddPairRow(matches);
	row = AddField(pair, "Modifier");
	fields.Add(pair, row);
	std::vector<std::string> modifiers;
	modifiers.push_back(ModifierLabel(AnyModifier, 0));
	modifierValues.push_back({ AnyModifier, 0 });
	unsigned int widest = 0;
	for (const ModifierName& modifier : Modifiers()) {
		modifiers.push_back(modifier.label);
		modifierValues.push_back({ (unsigned int)modifier.kind, modifier.id });
		widest = (std::max)(widest, (unsigned int)Texthook::GetTextSize(modifier.label,
			Tokens::Type::Body).x);
	}
	modifierWidth = 2 * COMBO_PADDING_X + widest + MP_ARROW_ROOM +
		(unsigned int)Texthook::GetTextSize("v", Tokens::Type::Body).x;
	modifierBox = row->Add(new Combohook(row->GetContent(), 0, 0, modifierWidth,
		&modifierIndex, modifiers), Rule::Fixed((int)modifierWidth));
	modifierBox->SetMaxVisible(MP_PICKER_ROWS);

	row = AddField(pair, "Level");
	fields.Add(pair, row);
	unsigned int boxWidth = 2 * INPUT_PADDING_X + 4 + (std::max)(
		(unsigned int)Texthook::GetTextSize("999", Tokens::Type::Body).x,
		(unsigned int)Texthook::GetTextSize("Any", Tokens::Type::Body).x);
	minBox = row->Add(Box(row->GetContent(), boxWidth, "Any"), Rule::Fixed((int)boxWidth));
	minBox->SetSelectOnFocus(true);
	row->AddSpace(MP_LEVEL_GAP);
	toLabel = row->Add(new Texthook(row->GetContent(), 0, 0, "to"));
	toLabel->SetColor(Tokens::Text::Muted);
	row->AddSpace(MP_LEVEL_GAP);
	maxBox = row->Add(Box(row->GetContent(), boxWidth, "Any"), Rule::Fixed((int)boxWidth));
	maxBox->SetSelectOnFocus(true);
	levelWidth = 2 * boxWidth + 2 * MP_LEVEL_GAP + toLabel->GetXSize();
	conditionsWidth = (std::max)((std::max)((std::max)(rankWidth, difficultyWidth), modifierWidth),
		(std::max)(levelWidth, (unsigned int)MP_INPUT_MIN));

	Flexhook* under = ListFoot()->Add(new Flexhook(ListFoot()->GetContent(), Flexhook::Row));
	under->SetPadding(MP_ADD_INSET, MP_FOOTER_GAP, 0, MP_FOOTER_FOOT);
	addAction = under->Add(Action(under->GetContent(), "+ Add rule", [this]() { wantAdd = true; }));

	picker = new Listhook(tab, 0, 0, 0, 0);
	picker->SetOnRowClicked([this](int row) { pickClicked = row; });
	std::vector<ListColumn> columns;
	columns.push_back(ListColumn("", CHECK_BOX_SIZE + CHECK_LABEL_GAP, 0, 0, Tokens::Text::Body));
	columns.push_back(ListColumn("", 0, 1, 0, Tokens::Text::Action, Tokens::Text::Selected));
	picker->SetColumns(columns);
	picker->SetRowPadding(MP_PICKER_PADDING);
	// It hangs over the rest of the editor, so it brings its own panel, and is
	// offered a press ahead of what it covers.
	picker->SetFloating(true);
	picker->SetZOrder(-1);
	picker->SetActive(false);

	Measure();
}

MapIconStyle MonsterPanel::ShownStyle(const Rule& rule) {
	unsigned int base = (unsigned int)ShownRank(rule);
	MapIconStyle style = base < MarkerCount() ? MarkerStyle(base) : MapIconStyle();
	rule.Apply(style);
	return style;
}

// The rules as something else left them: a revert, or a reload.
void MonsterPanel::TakeRules() {
	list->CancelRename();
	CloseRowMenu();
	menuDelete = -1;
	model = rules->Get();
	seenRevision = rules->Revision();
	modelStamp++;
	int index = editingIndex < (int)model.size() ? editingIndex : -1;
	if (index < 0 && editingIndex >= 0)
		list->SelectFirst();
	LoadEditing(index);
}

void MonsterPanel::Commit() {
	rules->Set(model);
	seenRevision = rules->Revision();
	modelStamp++;
}

void MonsterPanel::LoadEditing(int index) {
	ClosePicker();
	editingIndex = index;
	creating = false;
	nameBox->SetFocused(false);
	monstersBox->SetFocused(false);
	minBox->SetFocused(false);
	maxBox->SetFocused(false);
	if (index < 0)
		return;

	editing = model[index];
	for (int i = 0; i < RankCount; i++)
		rank[i] = (editing.ranks & (1u << i)) != 0;
	for (int i = 0; i < DifficultyCount; i++)
		difficulty[i] = (editing.difficulties & (1u << i)) != 0;

	// The modifiers offered, and after them the rule's own where it is one
	// that has no name.
	std::vector<std::string> modifiers;
	modifierValues.clear();
	modifiers.push_back(ModifierLabel(AnyModifier, 0));
	modifierValues.push_back({ AnyModifier, 0 });
	for (const ModifierName& modifier : Modifiers()) {
		modifiers.push_back(modifier.label);
		modifierValues.push_back({ (unsigned int)modifier.kind, modifier.id });
	}
	std::pair<unsigned int, unsigned int> held(editing.modifierKind, editing.modifierId);
	std::vector<std::pair<unsigned int, unsigned int>>::iterator found =
		std::find(modifierValues.begin(), modifierValues.end(), held);
	if (found == modifierValues.end()) {
		modifiers.push_back(ModifierLabel(held.first, held.second));
		modifierValues.push_back(held);
		found = modifierValues.end() - 1;
	}
	modifierIndex = (unsigned int)(found - modifierValues.begin());
	modifierBox->SetOptions(modifiers);

	ShowName(editing.name);
	WriteLevel(minBox, editing.minLevel);
	WriteLevel(maxBox, editing.maxLevel);
	UpdateSummary(true);
}

// The rule in hand is one just made, with the row from picked before it.
void MonsterPanel::BeginCreating(int from) {
	creating = true;
	createdFrom = from;
}

// Takes the rule in hand out, and picks the row given, or with none the rule
// that took its place, or with none after it the one before, or with none left
// the last of the ranks.
void MonsterPanel::RemoveEditing(int pick) {
	model.erase(model.begin() + editingIndex);
	Commit();
	if (pick >= 0 && pick < ExtraIdBase + (int)model.size()) {
		list->SetSelected(pick);
		LoadEditing(pick >= ExtraIdBase ? pick - ExtraIdBase : -1);
		return;
	}
	int next = (std::min)(editingIndex, (int)model.size() - 1);
	if (next >= 0)
		list->SetSelected(ExtraIdBase + next);
	else
		list->SelectLast();
	LoadEditing(next);
}

void MonsterPanel::ShowName(const std::string& name) {
	nameBox->SetText("%s", name.c_str());
	nameBox->SetTextPos(0);
}

// What the controls hold, put back into the list where it differs from what the
// list has.
void MonsterPanel::CollectEditing() {
	editing.name = Trim(nameBox->GetText());
	editing.ranks = 0;
	for (int i = 0; i < RankCount; i++)
		if (rank[i])
			editing.ranks |= 1u << i;
	editing.difficulties = 0;
	for (int i = 0; i < DifficultyCount; i++)
		if (difficulty[i])
			editing.difficulties |= 1u << i;
	if (modifierIndex < modifierValues.size()) {
		editing.modifierKind = modifierValues[modifierIndex].first;
		editing.modifierId = modifierValues[modifierIndex].second;
	}
	editing.minLevel = ReadLevel(minBox);
	editing.maxLevel = ReadLevel(maxBox);

	Rule kept = editing;
	kept.Normalize();
	if (kept != model[editingIndex]) {
		model[editingIndex] = kept;
		Commit();
	}
}

void MonsterPanel::DoRequests() {
	int renamed;
	std::string typed;
	if (list->TakeRename(renamed, typed) && renamed >= ExtraIdBase &&
			renamed - ExtraIdBase < (int)model.size()) {
		const int index = renamed - ExtraIdBase;
		typed = Trim(typed);
		if (typed != model[index].name) {
			model[index].name = typed;
			Commit();
			if (index == editingIndex)
				ShowName(typed);
		}
	}

	int menuFor;
	unsigned int menuX, menuY;
	if (list->TakeMenu(menuFor, menuX, menuY) && menuFor >= ExtraIdBase)
		OpenRowMenu(menuX, menuY, { MenuItem("Rename"), MenuItem("Delete", true, true) },
			[this, menuFor](unsigned int item) {
				if (item == 0)
					this->list->Rename(menuFor);
				else
					menuDelete = menuFor;
			});

	MarkerListMove move;
	const int count = (int)model.size();
	if (list->TakeMove(move) && move.id >= ExtraIdBase && move.id - ExtraIdBase < count &&
			(int)move.at < count) {
		const int from = move.id - ExtraIdBase;
		ListDrag::Move(model, (unsigned int)from, move.at);
		Commit();
		list->SetSelected(ExtraIdBase + (int)move.at);
		// The rule in hand keeps what its controls hold, at its new place.
		if (from == editingIndex)
			editingIndex = (int)move.at;
		else
			LoadEditing((int)move.at);
		// The rows are no longer the ones there were as a rule was made.
		createdFrom = -1;
	}

	const bool cancelled = createCancelled && creating, kept = createKept && creating;
	createCancelled = createKept = false;
	if (kept)
		creating = false;
	else if (cancelled)
		RemoveEditing(createdFrom);

	if (wantAdd) {
		wantAdd = false;
		const int from = list->GetSelected();
		model.push_back(Rule());
		Commit();
		list->SetSelected(ExtraIdBase + (int)model.size() - 1);
		LoadEditing((int)model.size() - 1);
		BeginCreating(from);
		wantNameFocus = true;
	}

	if (!handedRules.empty()) {
		const int from = list->GetSelected();
		model.insert(model.end(), handedRules.begin(), handedRules.end());
		handedRules.clear();
		Commit();
		list->SetSelected(ExtraIdBase + (int)model.size() - 1);
		LoadEditing((int)model.size() - 1);
		BeginCreating(from);
	}

	// A rule not yet kept is taken out as Discard takes it out, without asking.
	int id = menuDelete;
	menuDelete = -1;
	if ((id >= 0 || list->TakeRemove(id)) && editingIndex >= 0 && id == ExtraIdBase + editingIndex &&
			editingIndex < (int)rowLabels.size()) {
		const int asked = editingIndex;
		if (creating)
			RemoveEditing(createdFrom);
		else
			AskToDelete("Delete rule", "Delete " + rowLabels[asked] + "?",
				[this, asked]() { removeConfirmed = asked; });
	}

	// Only while the rule asked about is still the one in hand, which a reload
	// from another client could have changed under the dialog.
	int confirmed = removeConfirmed;
	removeConfirmed = -1;
	if (confirmed >= 0 && confirmed == editingIndex)
		RemoveEditing(-1);
}

// What the box says of the monsters picked while it is not being searched in:
// their names, or as many of them as the box has room for and a count of the
// rest, so a long list ends in a number and not part of a name.
void MonsterPanel::UpdateSummary(bool force) {
	size_t names = MonsterNames::All().size();
	unsigned int room = monstersBox->GetTextRoom();
	if (!force && names == summaryNames && room == summaryRoom &&
			editing.monsters == summaryMonsters && editing.superUniques == summaryUniques &&
			editing.cowKingHerd == summaryHerd)
		return;
	summaryNames = names;
	summaryRoom = room;
	summaryMonsters = editing.monsters;
	summaryUniques = editing.superUniques;
	summaryHerd = editing.cowKingHerd;

	std::vector<std::string> picked = MonsterNames::NamesOf(MonsterNames::All(),
		editing.monsters, editing.superUniques, editing.cowKingHerd);
	summary = JoinToFit(picked, ", ",
		[this](const std::string& said) { return monstersBox->Fits(said); });
	if (!pickerOpen) {
		monstersBox->SetText("%s", summary.c_str());
		monstersBox->SetTextPos(0);
	}
}

// With no name of its own the rule goes by what it matches, which is what the box
// says in the place of one.
void MonsterPanel::UpdatePlaceholder() {
	if (editingIndex >= 0 && editingIndex < (int)rowLabels.size() && editing.name.empty()) {
		const std::string& said = rowLabels[editingIndex];
		if (said != shownPlaceholder) {
			shownPlaceholder = said;
			nameBox->SetPlaceholder(said);
		}
	}
}

bool MonsterPanel::Chosen(unsigned int entry) {
	const MonsterNames::Entry& named = MonsterNames::All()[entry];
	if (named.kind == MonsterNames::Herd)
		return editing.cowKingHerd;
	const std::vector<unsigned int>& held = named.kind == MonsterNames::SuperUnique ?
		editing.superUniques : editing.monsters;
	for (unsigned int id : named.ids)
		if (std::find(held.begin(), held.end(), id) != held.end())
			return true;
	return false;
}

void MonsterPanel::OpenPicker() {
	pickerOpen = true;
	FillPicker();
}

// Filled from what is typed in the box, so the list narrows as the box does:
// what is already picked, of whatever kind, then the rest by kind, the few ubers
// and the super uniques ahead of the long run of monsters. The rows keep their
// places as they are ticked, and are put in order again only when the list is
// next filled.
void MonsterPanel::FillPicker() {
	const std::vector<MonsterNames::Entry>& entries = MonsterNames::All();
	pickerText = monstersBox->GetText();
	std::string needle = ToLower(Trim(pickerText));

	// One more group than there are kinds, for the picked.
	static const char* const Headings[] = { "Picked", "Ubers", "Super uniques", "Monsters" };
	static const MonsterNames::Kind Kinds[] = { MonsterNames::KindCount, MonsterNames::Uber,
		MonsterNames::SuperUnique, MonsterNames::Monster };
	// The herd is listed where the Cow King is.
	auto kindOf = [](const MonsterNames::Entry& entry) {
		return entry.kind == MonsterNames::Herd ? MonsterNames::SuperUnique : entry.kind;
	};

	std::vector<ListRow> rows;
	pickerEntries.clear();
	for (int group = 0; group < 4; group++) {
		std::vector<unsigned int> listed;
		for (unsigned int i = 0; i < entries.size(); i++) {
			if (!needle.empty() && entries[i].search.find(needle) == std::string::npos)
				continue;
			bool picked = Chosen(i);
			if (group == 0 ? picked : (!picked && kindOf(entries[i]) == Kinds[group]))
				listed.push_back(i);
		}
		if (listed.empty())
			continue;
		rows.push_back(ListRow({ Headings[group] }, true));
		pickerEntries.push_back(-1);
		for (unsigned int entry : listed) {
			ListRow row({ "", entries[entry].name });
			row.check = group == 0 ? 1 : 0;
			rows.push_back(row);
			pickerEntries.push_back((int)entry);
		}
	}
	if (rows.empty()) {
		ListRow none({ "", entries.empty() ? "Reading the game's tables" :
			"No monster by that name" });
		none.colors = { Tokens::Text::Muted, Tokens::Text::Muted };
		rows.push_back(none);
		pickerEntries.push_back(-1);
	}
	// A click not yet acted on was on a row that is no longer there.
	pickClicked = -1;
	picker->SetRows(rows);
	picker->SetScrollTop(0);
}

void MonsterPanel::TogglePick(int row) {
	if (row < 0 || row >= (int)pickerEntries.size() || pickerEntries[row] < 0)
		return;
	const MonsterNames::Entry& named = MonsterNames::All()[pickerEntries[row]];
	std::vector<unsigned int>& held = named.kind == MonsterNames::SuperUnique ?
		editing.superUniques : editing.monsters;
	bool chosen = Chosen((unsigned int)pickerEntries[row]);
	if (named.kind == MonsterNames::Herd) {
		editing.cowKingHerd = !chosen;
	} else if (chosen) {
		for (unsigned int id : named.ids)
			held.erase(std::remove(held.begin(), held.end(), id), held.end());
	} else {
		held.insert(held.end(), named.ids.begin(), named.ids.end());
		std::sort(held.begin(), held.end());
		held.erase(std::unique(held.begin(), held.end()), held.end());
	}
	picker->SetRowCheck(row, !chosen);
}

void MonsterPanel::ClosePicker() {
	if (!pickerOpen)
		return;
	pickerOpen = false;
	picker->SetActive(false);
	// Left holding a search, the box would read as though that were what the
	// rule is for.
	monstersBox->SetText("%s", summary.c_str());
	monstersBox->SetTextPos(0);
}

// A press inside the list takes the caret out of the box, so an unfocused box is
// not by itself a reason to shut the list: the press may be the one ticking a
// monster in it. Held while the mouse is on it, and while its scrollbar is being
// dragged, which carries the mouse off it.
bool MonsterPanel::PickerHasMouse() {
	if (!picker->IsActive())
		return false;
	if (picker->IsScrolling())
		return true;
	return picker->InRange((unsigned int)Hook::GetMouseX(), (unsigned int)Hook::GetMouseY());
}

void MonsterPanel::UpdatePicker() {
	// A tick arrives on the release, by which time the press has taken the caret
	// out of the box. It is given back, so the next monster can be searched for
	// without clicking into the box again.
	int picked = pickClicked;
	pickClicked = -1;
	if (picked >= 0 && pickerOpen) {
		picker->ClearSelection();
		TogglePick(picked);
		monstersBox->SetFocused(true);
	} else if (monstersBox->IsFocused()) {
		if (!pickerOpen)
			OpenPicker();
		else if (pickerText != monstersBox->GetText())
			FillPicker();
	} else if (pickerOpen && !PickerHasMouse()) {
		ClosePicker();
	}
}

void MonsterPanel::Sync() {
	if (MarkerCount() == 0)
		return;
	if (!built)
		BuildControls();

	if (rules->Revision() != seenRevision)
		TakeRules();
	// Saved, it is a rule like any other.
	if (creating && !BH::forge->HasChanges())
		creating = false;
	DoRequests();

	int selected = list->GetSelected();
	int index = selected >= ExtraIdBase ? selected - ExtraIdBase : -1;
	if (index >= (int)model.size()) {
		index = -1;
		list->SelectFirst();
	}
	if (index != editingIndex)
		LoadEditing(index);

	if (editingIndex >= 0) {
		UpdatePicker();
		CollectEditing();
		UpdateSummary(false);
		unsigned int base = (unsigned int)ShownRank(editing);
		editingBase = base < MarkerCount() ? MarkerStyle(base) : MapIconStyle();
	}
	RefreshLabels();
	UpdatePlaceholder();
}

std::string MonsterPanel::MarkersCaption() {
	return MP_MARKERS_CAPTION;
}

// What each rule's row says: its name, or with none what it matches in a few
// words. The whole of what it matches is said over the row. Worked out again
// only when the rules or the names they are said with have changed.
void MonsterPanel::RefreshLabels() {
	const std::vector<MonsterNames::Entry>& entries = MonsterNames::All();
	if (labelsStamp == modelStamp && labelsNames == entries.size())
		return;
	labelsStamp = modelStamp;
	labelsNames = entries.size();
	rowLabels.clear();
	rowHelps.clear();
	for (const Rule& rule : model) {
		std::vector<std::string> names =
			MonsterNames::NamesOf(entries, rule.monsters, rule.superUniques, rule.cowKingHerd);
		rowLabels.push_back(rule.name.empty() ? Summary(rule, names) : rule.name);
		rowHelps.push_back(Summary(rule, names, 0));
	}
}

void MonsterPanel::AppendRows(std::vector<MarkerListRow>& rows) {
	RefreshLabels();
	rows.push_back(MarkerListRow::Caption(MP_RULES_CAPTION, MP_RULES_HELP));
	for (unsigned int i = 0; i < model.size(); i++)
		rows.push_back(MarkerListRow::Marker(ExtraIdBase + (int)i, rowLabels[i],
			ShownStyle(model[i]), rowHelps[i]).Movable().Removable().Named(model[i].name));
}

void MonsterPanel::MeasureExtra(unsigned int& labelWidth, unsigned int& detailMinWidth,
		unsigned int& detailHeight, unsigned int& listMinHeight) {
	listMinHeight = (std::min)(listMinHeight, (unsigned int)MP_LIST_MIN_HEIGHT);
	if (!built)
		return;

	labelWidth = (std::max)(labelWidth, editor->GetNaturalLabelWidth());
	editor->SetLabelWidth(labelWidth);

	detailMinWidth = (std::max)(detailMinWidth,
		(std::max)(editor->GetMinXSize(), labelWidth + conditionsWidth));
	detailHeight = (std::max)(detailHeight, MP_FORM_ROWS * MAP_ICON_ROW_HEIGHT +
		MP_NAME_GAP + MP_SECTION_GAP + editor->GetHeightFor(editor->GetMinXSize()));
}

// The form lays itself out, so all that is left is to say whether it is there,
// to share its width among the fields that go two to a row, and to hang the list
// of monsters off its box.
void MonsterPanel::ShowExtra(int selectedId) {
	if (!built)
		return;

	bool on = editingIndex >= 0 && selectedId == ExtraIdBase + editingIndex;
	form->SetActive(on);
	picker->SetActive(on && pickerOpen);
	if (!on)
		return;
	if (wantNameFocus) {
		wantNameFocus = false;
		nameBox->SetFocused(true);
	}
	editor->SetLabelWidth(LabelWidth());
	LayOutNow();
	fields.Share(form->GetXSize());

	// Under the box it is filled from, or over it where the screen has no room
	// under. The list is the tab's and the box its row's, so the box is asked
	// where on screen it is.
	if (pickerOpen) {
		unsigned int rowCount = (std::min)((unsigned int)pickerEntries.size(),
			(unsigned int)MP_PICKER_ROWS);
		unsigned int height = (std::max)(rowCount, 1u) * picker->GetRowHeight();
		unsigned int boxX = monstersBox->GetX() - tab->GetX();
		unsigned int boxY = monstersBox->GetY() - tab->GetY();
		unsigned int screenBelow = monstersBox->GetY() + monstersBox->GetYSize() + MP_PICKER_DROP;
		picker->SetBaseX(boxX);
		if (screenBelow + height + MP_PICKER_DROP > Hook::GetScreenHeight() &&
				boxY >= height + MP_PICKER_DROP)
			picker->SetBaseY(boxY - MP_PICKER_DROP - height);
		else
			picker->SetBaseY(boxY + monstersBox->GetYSize() + MP_PICKER_DROP);
		picker->SetSize(monstersBox->GetXSize(), height);
	}
}

void MonsterPanel::OnClose() {
	MarkerPanel::OnClose();
	if (!built)
		return;
	ClosePicker();
	nameBox->SetFocused(false);
	monstersBox->SetFocused(false);
	minBox->SetFocused(false);
	maxBox->SetFocused(false);
}
