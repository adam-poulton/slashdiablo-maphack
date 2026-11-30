#include "ConditionForm.h"
#include <algorithm>
#include "ForgeControls.h"
#include "../Item/ConditionStats.h"
#include "../../StatDescriptions.h"
#include "../../StringUtil.h"
#include "../../Drawing/Advanced/Listhook/Listhook.h"
#include "../../Drawing/Advanced/MapIconhook/MapIconhook.h"
#include "../../Drawing/Advanced/Scrollhook/Scrollhook.h"

using namespace Drawing;
using namespace ForgeControls;

// The pitch the rows are laid out on, which is the marker editor's, so a form
// beside one reads to the same rhythm.
#define CF_ROW_HEIGHT		MAP_ICON_ROW_HEIGHT

#define CF_GAP				6
#define CF_CHECK_GAP		10
#define CF_INPUT_MIN		150

// How many names a list under a box shows before it scrolls, how far under the
// box it hangs, clear of the panel it draws itself on, and how much taller than
// its text a row is, so one tick box does not sit against the next.
#define CF_PICKER_ROWS		9
#define CF_PICKER_DROP		5
#define CF_PICKER_PADDING	6

// The digits a stat's value and a stat's number can have, and the rows of
// skills.txt looked through for skills that have a name.
#define CF_VALUE_DIGITS		6
#define CF_NUMBER_DIGITS	3
#define CF_SKILL_ROWS		400

namespace {
	const char* const GradeLabels[3] = { "Normal", "Exceptional", "Elite" };
	const char* const IdentifiedLabels[] = { "Either", "Identified", "Unidentified" };
	const char* const RunewordLabels[] = { "Either", "Runeword", "Not a runeword" };

	// How a stat's number is asked for. The filter has no "at least": it is
	// written as more than one less.
	const char* const OpLabels[] = { "at least", "exactly", "less than" };
	enum Op { AtLeast, Exactly, LessThan };

	// After the kinds offered by name: several stats added together, and a stat
	// written out by hand, for one the filter has a word for that is not offered.
	const char* const SumLabel = "Sum of stats";
	const char* const AsWrittenLabel = "Written out";

	// What the number on the end of a stat's word picks out runs on past
	// ConditionStats::Param for these two.
	const unsigned int SumParam = ConditionStats::NumberParam + 1;
	const unsigned int WrittenParam = ConditionStats::NumberParam + 2;

	// The names of the stats a sum adds, with plus signs between them, or as
	// many of them as there is room for and a count of the rest.
	std::string SumSaid(const std::vector<std::string>& words, size_t most) {
		std::string said;
		for (size_t shown = words.size(); shown > 0; shown--) {
			said.clear();
			for (size_t i = 0; i < shown; i++)
				said += (i > 0 ? " + " : "") + ConditionStats::Label(words[i], nullptr);
			if (shown < words.size())
				said += " +" + std::to_string(words.size() - shown);
			if (said.size() <= most)
				break;
		}
		return said;
	}

	std::vector<std::string> Labels(const char* const* labels, unsigned int count) {
		return std::vector<std::string>(labels, labels + count);
	}
}

Hook* ConditionForm::Own(Hook* hook) {
	all.push_back(hook);
	return hook;
}

ConditionForm::Bounds ConditionForm::MakeBounds(const char* label, unsigned int digits) {
	Bounds bounds;
	unsigned int width = NumberWidth(digits, "Any");
	bounds.label = FieldLabel(content, label);
	bounds.min = Box(content, width, "Any");
	bounds.min->SetSelectOnFocus(true);
	bounds.to = FieldLabel(content, "to");
	bounds.to->SetColor(Tokens::Text::Muted);
	bounds.max = Box(content, width, "Any");
	bounds.max->SetSelectOnFocus(true);
	bounds.digits = digits;
	Own(bounds.label);
	Own(bounds.min);
	Own(bounds.to);
	Own(bounds.max);
	return bounds;
}

ConditionForm::ConditionForm(HookGroup* tab) : tab(tab), qualityIndex(0), etherealIndex(0),
		identifiedIndex(0), runewordIndex(0), makeIndex(0), gemTypeIndex(0), gameIndex(0),
		difficultyIndex(0), laidOutSections(0), statCount(0), wantAddStat(false), wantRemoveStat(-1),
		wantJoinStat(-1), entries(NULL), picker(NULL), pickerOpen(false), target(NoTarget),
		targetStat(0), targetBox(NULL) {
	for (bool& each : grade)
		each = false;

	box = new Scrollhook(tab, 0, 0, 0, 0);
	box->SetActive(false);
	content = box->GetContent();

	itemsLabel = (Texthook*)Own(FieldLabel(content, "Items"));
	itemsBox = (Inputhook*)Own(Box(content, CF_INPUT_MIN, "Any item"));
	notItemsLabel = (Texthook*)Own(FieldLabel(content, "But not"));
	notItemsBox = (Inputhook*)Own(Box(content, CF_INPUT_MIN, "No item left out"));
	// What they show at rest is what was picked, not something to search for.
	itemsBox->SetClearOnFocus(true);
	notItemsBox->SetClearOnFocus(true);

	std::vector<std::string> qualities, ethereals, makes, gems, games, difficulties;
	for (unsigned int i = 0; i < ConditionRows::QualityCount; i++)
		qualities.push_back(ConditionRows::QualityLabel(i));
	for (unsigned int i = 0; i < ConditionRows::EtherealCount; i++)
		ethereals.push_back(ConditionRows::EtherealLabel(i));
	for (unsigned int i = 0; i < ConditionRows::MakeCount; i++)
		makes.push_back(ConditionRows::MakeLabel(i));
	for (unsigned int i = 0; i <= ConditionRows::GemTypes; i++)
		gems.push_back(ConditionRows::GemTypeLabel(i));
	for (unsigned int i = 0; i < ConditionRows::GameTypeCount; i++)
		games.push_back(ConditionRows::GameTypeLabel(i));
	for (unsigned int i = 0; i <= ConditionRows::Difficulties; i++)
		difficulties.push_back(ConditionRows::DifficultyLabel(i));

	qualityLabel = (Texthook*)Own(FieldLabel(content, "Quality"));
	qualityBox = (Combohook*)Own(Combo(content, ComboWidth(qualities), &qualityIndex, qualities));
	gradeLabel = (Texthook*)Own(FieldLabel(content, "Grade"));
	for (int i = 0; i < 3; i++)
		gradeChecks[i] = (Checkhook*)Own(Check(content, &grade[i], GradeLabels[i]));
	etherealLabel = (Texthook*)Own(FieldLabel(content, "Ethereal"));
	etherealBox = (Combohook*)Own(Combo(content, ComboWidth(ethereals), &etherealIndex, ethereals));
	std::vector<std::string> identifieds = Labels(IdentifiedLabels, 3);
	identifiedLabel = (Texthook*)Own(FieldLabel(content, "Identified"));
	identifiedBox = (Combohook*)Own(Combo(content, ComboWidth(identifieds), &identifiedIndex,
		identifieds));
	std::vector<std::string> runewords = Labels(RunewordLabels, 3);
	runewordLabel = (Texthook*)Own(FieldLabel(content, "Runeword"));
	runewordBox = (Combohook*)Own(Combo(content, ComboWidth(runewords), &runewordIndex,
		runewords));
	makeLabel = (Texthook*)Own(FieldLabel(content, "Make"));
	makeBox = (Combohook*)Own(Combo(content, ComboWidth(makes), &makeIndex, makes));

	sockets = MakeBounds("Sockets", 1);
	level = MakeBounds("Item level", 2);
	rune = MakeBounds("Rune", 2);
	gem = MakeBounds("Gem grade", 1);
	gemTypeLabel = (Texthook*)Own(FieldLabel(content, "Gem type"));
	gemTypeBox = (Combohook*)Own(Combo(content, ComboWidth(gems), &gemTypeIndex, gems));

	addStat = (Texthook*)Own(Link(content, "+ Stat", OnAddStatClicked, this));

	gameLabel = (Texthook*)Own(FieldLabel(content, "Game"));
	gameBox = (Combohook*)Own(Combo(content, ComboWidth(games), &gameIndex, games));
	filter = MakeBounds("Filter level", 1);
	character = MakeBounds("Char level", 2);
	difficultyLabel = (Texthook*)Own(FieldLabel(content, "Difficulty"));
	difficultyBox = (Combohook*)Own(Combo(content, ComboWidth(difficulties), &difficultyIndex,
		difficulties));

	moreLabel = (Texthook*)Own(FieldLabel(content, "And"));
	moreBox = (Inputhook*)Own(Box(content, CF_INPUT_MIN, "Anything else, as BH.cfg writes it"));
	problemText = (Texthook*)Own(FieldLabel(content, ""));
	problemText->SetColor(Tokens::Text::Danger);
}

void ConditionForm::BuildPicker() {
	picker = new Listhook(tab, 0, 0, 0, 0);
	std::vector<ListColumn> columns;
	columns.push_back(ListColumn("", CHECK_BOX_SIZE + CHECK_LABEL_GAP, 0, 0, Tokens::Text::Body));
	columns.push_back(ListColumn("", 0, 1, 0, Tokens::Text::Action, Tokens::Text::Selected));
	picker->SetColumns(columns);
	picker->SetRowPadding(CF_PICKER_PADDING);
	// It hangs over the rest of the editor, so it brings its own panel, and is
	// offered a press ahead of what it covers.
	picker->SetFloating(true);
	picker->SetZOrder(-1);
	picker->SetActive(false);
}

std::string ConditionForm::SkillName(int skill) {
	// The table answers with what it was asked where it has no such skill.
	std::string asked = std::to_string(skill);
	std::string name = StatDescriptions::GetSkillName(asked);
	return name == asked ? std::string() : name;
}

// ---------------------------------------------------------------------------
// Stat rows

ConditionForm::StatWidget* ConditionForm::MakeStat(unsigned int index) {
	StatWidget* widget = new StatWidget();
	widget->form = this;
	widget->index = index;
	widget->kindIndex = widget->opIndex = widget->tabIndex = widget->classIndex = 0;
	widget->skill = 0;
	widget->orPrevious = false;

	std::vector<std::string> kinds, tabs, classes;
	for (const ConditionStats::Kind& kind : ConditionStats::Kinds())
		kinds.push_back(kind.label);
	kinds.push_back(SumLabel);
	kinds.push_back(AsWrittenLabel);
	for (const ConditionStats::Choice& choice : ConditionStats::Tabs())
		tabs.push_back(choice.label);
	for (const ConditionStats::Choice& choice : ConditionStats::Classes())
		classes.push_back(choice.label);

	widget->join = (Texthook*)Own(Link(content, "Has", OnJoinStatClicked, widget));
	widget->kind = (Combohook*)Own(Combo(content, CF_INPUT_MIN, &widget->kindIndex, kinds));
	widget->remove = (Texthook*)Own(Link(content, "Remove", OnRemoveStatClicked, widget));
	widget->tab = (Combohook*)Own(Combo(content, ComboWidth(tabs), &widget->tabIndex, tabs));
	widget->classes = (Combohook*)Own(Combo(content, ComboWidth(classes), &widget->classIndex,
		classes));
	widget->skillBox = (Inputhook*)Own(Box(content, CF_INPUT_MIN, "Which skill"));
	widget->skillBox->SetClearOnFocus(true);
	widget->numberBox = (Inputhook*)Own(Box(content, NumberWidth(CF_NUMBER_DIGITS, "Number"),
		"Number"));
	widget->numberBox->SetSelectOnFocus(true);
	widget->sumBox = (Inputhook*)Own(Box(content, CF_INPUT_MIN, "Which stats"));
	widget->sumBox->SetClearOnFocus(true);
	widget->rawBox = (Inputhook*)Own(Box(content, CF_INPUT_MIN, "As BH.cfg names it"));
	widget->op = (Combohook*)Own(Combo(content, ComboWidth(Labels(OpLabels, 3)),
		&widget->opIndex, Labels(OpLabels, 3)));
	widget->value = (Inputhook*)Own(Box(content, NumberWidth(CF_VALUE_DIGITS, "How many"),
		"How many"));
	widget->value->SetSelectOnFocus(true);
	return widget;
}

void ConditionForm::EnsureStats(unsigned int count) {
	while (stats.size() < count)
		stats.push_back(MakeStat((unsigned int)stats.size()));
}

// What the stat's row needs said besides the stat: a ConditionStats::Param, or
// one of the two that come after them.
unsigned int ConditionForm::ParamOf(const StatWidget& widget) const {
	const std::vector<ConditionStats::Kind>& kinds = ConditionStats::Kinds();
	if (widget.kindIndex == kinds.size())
		return SumParam;
	if (widget.kindIndex > kinds.size())
		return WrittenParam;
	return kinds[widget.kindIndex].param;
}

void ConditionForm::ClearStat(StatWidget& widget) {
	widget.kindIndex = widget.tabIndex = widget.classIndex = 0;
	widget.opIndex = AtLeast;
	widget.skill = 0;
	widget.sumWords.clear();
	widget.sumShown = "\n";
	widget.orPrevious = false;
	widget.value->Clear();
	widget.numberBox->Clear();
	widget.rawBox->Clear();
}

void ConditionForm::LoadStat(StatWidget& widget, const ConditionRows::StatRow& row) {
	ClearStat(widget);
	widget.orPrevious = row.orPrevious;

	unsigned int kind = 0;
	int param = 0;
	if (ConditionStats::Split(row.what, kind, param)) {
		widget.kindIndex = kind;
		switch (ConditionStats::Kinds()[kind].param) {
		case ConditionStats::TabParam: {
			const std::vector<ConditionStats::Choice>& tabs = ConditionStats::Tabs();
			for (unsigned int i = 0; i < tabs.size(); i++)
				if (tabs[i].number == param)
					widget.tabIndex = i;
			// A tab with no name here is kept as it was written.
			if (tabs[widget.tabIndex].number != param) {
				widget.kindIndex = (unsigned int)ConditionStats::Kinds().size() + 1;
				FillBox(widget.rawBox, row.what);
			}
			break;
		}
		case ConditionStats::ClassParam: {
			const std::vector<ConditionStats::Choice>& classes = ConditionStats::Classes();
			for (unsigned int i = 0; i < classes.size(); i++)
				if (classes[i].number == param)
					widget.classIndex = i;
			if (classes[widget.classIndex].number != param) {
				widget.kindIndex = (unsigned int)ConditionStats::Kinds().size() + 1;
				FillBox(widget.rawBox, row.what);
			}
			break;
		}
		case ConditionStats::SkillParam:
			widget.skill = param;
			break;
		case ConditionStats::NumberParam:
			WriteNumber(widget.numberBox, param, -1);
			break;
		default:
			break;
		}
	} else if (ConditionStats::SplitSum(row.what, widget.sumWords)) {
		widget.kindIndex = (unsigned int)ConditionStats::Kinds().size();
	} else {
		widget.kindIndex = (unsigned int)ConditionStats::Kinds().size() + 1;
		FillBox(widget.rawBox, row.what);
	}

	// More than nineteen is shown as at least twenty.
	if (row.op == '>') {
		widget.opIndex = AtLeast;
		WriteNumber(widget.value, row.value + 1, -1);
	} else {
		widget.opIndex = row.op == '=' ? Exactly : LessThan;
		WriteNumber(widget.value, row.value, -1);
	}
}

// False for a row that does not say enough yet to be asked: no number, or no
// stat written out.
bool ConditionForm::ReadStat(StatWidget& widget, ConditionRows::StatRow& row) {
	int value = ReadNumber(widget.value, CF_VALUE_DIGITS, -1);
	if (value < 0)
		return false;

	const std::vector<ConditionStats::Kind>& kinds = ConditionStats::Kinds();
	std::string what;
	if (widget.kindIndex == kinds.size()) {
		// One stat is not a sum.
		if (widget.sumWords.size() < 2)
			return false;
		for (const std::string& word : widget.sumWords)
			what += (what.empty() ? "" : "+") + word;
	} else if (widget.kindIndex > kinds.size()) {
		what = Trim(widget.rawBox->GetText());
		ConditionRows::StatRow asked;
		if (!ConditionRows::IsComparison(what + "=0", asked))
			return false;
	} else {
		int param = 0;
		switch (kinds[widget.kindIndex].param) {
		case ConditionStats::TabParam:
			param = ConditionStats::Tabs()[widget.tabIndex].number;
			break;
		case ConditionStats::ClassParam:
			param = ConditionStats::Classes()[widget.classIndex].number;
			break;
		case ConditionStats::SkillParam:
			param = widget.skill;
			break;
		case ConditionStats::NumberParam:
			param = ReadNumber(widget.numberBox, CF_NUMBER_DIGITS, -1);
			if (param < 0)
				return false;
			break;
		default:
			break;
		}
		what = ConditionStats::Join(widget.kindIndex, param);
	}

	row.what = what;
	row.orPrevious = widget.orPrevious && widget.index > 0;
	switch (widget.opIndex) {
	case AtLeast:
		// At least nothing is asked of everything, so it is at least one.
		row.op = '>';
		row.value = value > 0 ? value - 1 : 0;
		break;
	case Exactly:
		row.op = '=';
		row.value = value;
		break;
	default:
		row.op = '<';
		row.value = value;
		break;
	}
	return true;
}

void ConditionForm::CopyStat(StatWidget& onto, StatWidget& from) {
	onto.kindIndex = from.kindIndex;
	onto.opIndex = from.opIndex;
	onto.tabIndex = from.tabIndex;
	onto.classIndex = from.classIndex;
	onto.skill = from.skill;
	onto.sumWords = from.sumWords;
	onto.sumShown = "\n";
	onto.orPrevious = from.orPrevious;
	FillBox(onto.value, from.value->GetText());
	FillBox(onto.numberBox, from.numberBox->GetText());
	FillBox(onto.rawBox, from.rawBox->GetText());
}

// ---------------------------------------------------------------------------
// Filling and reading

void ConditionForm::LoadBounds(Bounds& bounds, int min, int max) {
	WriteNumber(bounds.min, min, ConditionRows::NoBound);
	WriteNumber(bounds.max, max, ConditionRows::NoBound);
}

void ConditionForm::ReadBounds(Bounds& bounds, int& min, int& max) {
	min = ReadNumber(bounds.min, bounds.digits, ConditionRows::NoBound);
	max = ReadNumber(bounds.max, bounds.digits, ConditionRows::NoBound);
}

void ConditionForm::Load(const ConditionRows::Rows& rows) {
	Close();
	itemWords = ItemNames::Words(rows.items);
	notItemWords = ItemNames::Words(rows.notItems);
	qualityIndex = rows.quality;
	for (int i = 0; i < 3; i++)
		grade[i] = (rows.grades & (1u << i)) != 0;
	makeIndex = rows.make;
	etherealIndex = rows.ethereal;
	identifiedIndex = rows.identified;
	runewordIndex = rows.runeword;
	LoadBounds(sockets, rows.minSockets, rows.maxSockets);
	LoadBounds(level, rows.minLevel, rows.maxLevel);
	LoadBounds(rune, rows.minRune, rows.maxRune);
	LoadBounds(gem, rows.minGem, rows.maxGem);
	gemTypeIndex = rows.gemType;
	gameIndex = rows.gameType;
	LoadBounds(filter, rows.minFilter, rows.maxFilter);
	LoadBounds(character, rows.minChar, rows.maxChar);
	difficultyIndex = rows.difficulty;
	FillBox(moreBox, rows.more);

	statCount = (unsigned int)rows.stats.size();
	EnsureStats(statCount);
	for (unsigned int i = 0; i < statCount; i++)
		LoadStat(*stats[i], rows.stats[i]);

	itemsShown = notItemsShown = "\n";
	ShowSummaries();
	box->SetScrollRow(0);
}

void ConditionForm::Read(ConditionRows::Rows& into) {
	into.items = ItemNames::Joined(itemWords);
	into.notItems = ItemNames::Joined(notItemWords);
	into.quality = qualityIndex;
	into.grades = 0;
	for (int i = 0; i < 3; i++)
		if (grade[i])
			into.grades |= 1u << i;
	into.make = makeIndex;
	into.ethereal = etherealIndex;
	into.identified = identifiedIndex;
	into.runeword = runewordIndex;
	ReadBounds(sockets, into.minSockets, into.maxSockets);
	ReadBounds(level, into.minLevel, into.maxLevel);
	ReadBounds(rune, into.minRune, into.maxRune);
	ReadBounds(gem, into.minGem, into.maxGem);
	into.gemType = gemTypeIndex;
	into.gameType = gameIndex;
	ReadBounds(filter, into.minFilter, into.maxFilter);
	ReadBounds(character, into.minChar, into.maxChar);
	into.difficulty = difficultyIndex;
	into.more = Trim(moreBox->GetText());

	// A row that does not say enough yet is left out, and the row after it is
	// then an alternative to nothing, so it is asked in its own right.
	into.stats.clear();
	bool previous = false;
	for (unsigned int i = 0; i < statCount; i++) {
		ConditionRows::StatRow row;
		bool said = ReadStat(*stats[i], row);
		if (said) {
			row.orPrevious = row.orPrevious && previous;
			into.stats.push_back(row);
		}
		previous = said;
	}
}

void ConditionForm::SetProblem(const std::string& said) {
	problem = said;
}

void ConditionForm::Close() {
	if (picker)
		ClosePicker();
	for (Hook* hook : all) {
		Inputhook* input = dynamic_cast<Inputhook*>(hook);
		if (input)
			input->SetFocused(false);
	}
}

// ---------------------------------------------------------------------------
// The lists names are picked from

void ConditionForm::EnsureSkills() {
	if (!skills.empty())
		return;
	for (int number = 0; number < CF_SKILL_ROWS; number++) {
		std::string name = SkillName(number);
		if (name.empty())
			continue;
		Skill skill;
		skill.number = number;
		skill.name = name;
		skill.search = ToLower(name);
		skills.push_back(skill);
	}
	std::sort(skills.begin(), skills.end(), [](const Skill& a, const Skill& b) {
		return a.search < b.search;
	});
}

std::vector<std::string>& ConditionForm::WordsOf(Target which) {
	if (which == SumTarget && targetStat < statCount)
		return stats[targetStat]->sumWords;
	return which == NotItemsTarget ? notItemWords : itemWords;
}

// What a box of items says while it is not being searched in: their names, or
// as many of them as the box has room for and a count of the rest.
std::string ConditionForm::Summary(Target which) {
	static const std::vector<ItemNames::Entry> none;
	Inputhook* shown = which == NotItemsTarget ? notItemsBox : itemsBox;
	return ItemNames::Summary(entries ? *entries : none, WordsOf(which),
		shown->GetCharacterLimit());
}

void ConditionForm::ShowSummaries() {
	std::string items = Summary(ItemsTarget), notItems = Summary(NotItemsTarget);
	if (items != itemsShown && !(pickerOpen && target == ItemsTarget)) {
		itemsShown = items;
		FillBox(itemsBox, items);
	}
	if (notItems != notItemsShown && !(pickerOpen && target == NotItemsTarget)) {
		notItemsShown = notItems;
		FillBox(notItemsBox, notItems);
	}
	// A skill's box says the skill it holds, by name once the game's tables
	// are there to name it.
	for (unsigned int i = 0; i < statCount; i++) {
		StatWidget& widget = *stats[i];
		if (!(pickerOpen && target == SkillTarget && targetStat == i)) {
			std::string name = SkillName(widget.skill);
			ShowText(widget.skillBox,
				name.empty() ? "Skill " + std::to_string(widget.skill) : name);
		}
		// And a sum's box the stats it adds.
		if (!(pickerOpen && target == SumTarget && targetStat == i)) {
			std::string sum = SumSaid(widget.sumWords, widget.sumBox->GetCharacterLimit());
			if (sum != widget.sumShown) {
				widget.sumShown = sum;
				FillBox(widget.sumBox, sum);
			}
		}
	}
}

void ConditionForm::OpenPicker(Target which, unsigned int stat, Inputhook* opened) {
	pickerOpen = true;
	target = which;
	targetStat = stat;
	targetBox = opened;
	FillPicker();
}

// Filled from what is typed in the box, so the list narrows as the box does. A
// list of items leads with what is already picked, then the kinds of item, then
// the items; the rows keep their places as they are ticked, and are put in order
// again only when the list is next filled.
void ConditionForm::FillPicker() {
	pickerText = targetBox->GetText();
	std::string needle = ToLower(Trim(pickerText));
	std::vector<ListRow> listed;
	pickerWords.clear();
	pickerSkills.clear();

	auto heading = [&](const char* text) {
		listed.push_back(ListRow({ text }, true));
		pickerWords.push_back(std::string());
		pickerSkills.push_back(-1);
	};
	auto add = [&](const std::string& word, int skill, const std::string& name, bool ticked) {
		ListRow row({ "", name });
		row.check = ticked ? 1 : 0;
		listed.push_back(row);
		pickerWords.push_back(word);
		pickerSkills.push_back(skill);
	};

	if (target == SkillTarget) {
		EnsureSkills();
		int held = targetStat < statCount ? stats[targetStat]->skill : -1;
		for (const Skill& skill : skills)
			if (needle.empty() || skill.search.find(needle) != std::string::npos)
				add(std::string(), skill.number, skill.name, skill.number == held);
	} else if (target == SumTarget) {
		// Few enough to list whole, each where it always is.
		std::vector<std::string>& words = WordsOf(target);
		for (const std::string& word : ConditionStats::SumWords()) {
			std::string name = ConditionStats::Label(word, nullptr);
			if (!needle.empty() && ToLower(name).find(needle) == std::string::npos)
				continue;
			add(word, -1, name, std::find(words.begin(), words.end(), word) != words.end());
		}
	} else {
		static const std::vector<ItemNames::Entry> none;
		const std::vector<ItemNames::Entry>& offered = entries ? *entries : none;
		std::vector<std::string>& words = WordsOf(target);
		auto picked = [&words](const std::string& word) {
			return std::find(words.begin(), words.end(), word) != words.end();
		};

		// What is picked, in the order it was picked, whether or not it is
		// anything the game has: a word that names nothing can still be taken
		// back out.
		bool any = false;
		for (const std::string& word : words) {
			std::string name = ItemNames::NameOf(offered, word);
			if (!needle.empty() && ToLower(name + " " + word).find(needle) == std::string::npos)
				continue;
			if (!any)
				heading("Picked");
			any = true;
			add(word, -1, name, true);
		}
		static const char* const Headings[] = { "Kinds of item", "Items" };
		for (int group = 0; group < 2; group++) {
			any = false;
			for (const ItemNames::Entry& entry : offered) {
				if (entry.kind != (group == 0) || picked(entry.word))
					continue;
				if (!needle.empty() && entry.search.find(needle) == std::string::npos)
					continue;
				if (!any)
					heading(Headings[group]);
				any = true;
				add(entry.word, -1, entry.name, false);
			}
		}
	}

	if (listed.empty()) {
		bool reading = target == SkillTarget ? skills.empty() : (!entries || entries->empty());
		ListRow none({ "", reading ? "Reading the game's tables" : "Nothing by that name" });
		none.colors = { Tokens::Text::Muted, Tokens::Text::Muted };
		listed.push_back(none);
		pickerWords.push_back(std::string());
		pickerSkills.push_back(-1);
	}
	picker->SetRows(listed);
	picker->SetScrollTop(0);
}

// An item is ticked or unticked, and any number of them can be. A skill is the
// one skill its row asks about, so picking it is the end of picking.
void ConditionForm::TakePick(int row) {
	if (row < 0 || row >= (int)pickerWords.size())
		return;
	if (target == SkillTarget) {
		if (pickerSkills[row] < 0 || targetStat >= statCount)
			return;
		stats[targetStat]->skill = pickerSkills[row];
		ClosePicker();
		return;
	}

	if (pickerWords[row].empty())
		return;
	const std::string word = pickerWords[row];
	std::vector<std::string>& words = WordsOf(target);
	std::vector<std::string>::iterator held = std::find(words.begin(), words.end(), word);
	bool chosen = held != words.end();
	if (chosen)
		words.erase(held);
	else
		words.push_back(word);
	picker->SetRowCheck(row, !chosen);
	// What was searched for stays, for ticking another of the same, and is
	// typed over by whatever is searched for next.
	targetBox->SetFocused(true);
	targetBox->SelectAll();
}

void ConditionForm::ClosePicker() {
	if (!pickerOpen)
		return;
	pickerOpen = false;
	picker->SetActive(false);
	// Left holding a search, the box would read as though that were what is
	// asked for.
	if (targetBox) {
		targetBox->SetFocused(false);
		targetBox->Clear();
	}
	itemsShown = notItemsShown = "\n";
	if (target == SumTarget && targetStat < statCount)
		stats[targetStat]->sumShown = "\n";
	target = NoTarget;
	targetBox = NULL;
}

// A press inside the list takes the caret out of the box, so an unfocused box is
// not by itself a reason to shut the list: the press may be the one ticking a
// name in it. Held while the mouse is on it, and while its scrollbar is being
// dragged, which carries the mouse off it.
bool ConditionForm::PickerHasMouse() {
	if (!picker->IsActive())
		return false;
	if (picker->IsScrolling())
		return true;
	return picker->InRange((unsigned int)Hook::GetMouseX(), (unsigned int)Hook::GetMouseY());
}

void ConditionForm::UpdatePicker() {
	// The box whose list should be open: the one being typed in.
	Target wanted = NoTarget;
	unsigned int wantedStat = 0;
	Inputhook* wantedBox = NULL;
	if (itemsBox->IsActive() && itemsBox->IsFocused()) {
		wanted = ItemsTarget;
		wantedBox = itemsBox;
	} else if (notItemsBox->IsActive() && notItemsBox->IsFocused()) {
		wanted = NotItemsTarget;
		wantedBox = notItemsBox;
	}
	for (unsigned int i = 0; i < statCount && wanted == NoTarget; i++) {
		if (stats[i]->skillBox->IsActive() && stats[i]->skillBox->IsFocused()) {
			wanted = SkillTarget;
			wantedStat = i;
			wantedBox = stats[i]->skillBox;
		} else if (stats[i]->sumBox->IsActive() && stats[i]->sumBox->IsFocused()) {
			wanted = SumTarget;
			wantedStat = i;
			wantedBox = stats[i]->sumBox;
		}
	}

	// A tick arrives on the release, by which time the press has taken the caret
	// out of the box.
	int clicked = picker->TakeClickedRow();
	if (clicked >= 0 && pickerOpen) {
		picker->ClearSelection();
		TakePick(clicked);
	} else if (wanted != NoTarget) {
		if (!pickerOpen || wantedBox != targetBox) {
			ClosePicker();
			OpenPicker(wanted, wantedStat, wantedBox);
		} else if (pickerText != targetBox->GetText()) {
			FillPicker();
		}
	} else if (pickerOpen && (!PickerHasMouse() || !targetBox->IsActive())) {
		ClosePicker();
	}
}

// Under the box it is filled from, or over it where the screen has no room
// under. The box is somewhere in a scrolling box, so where it is on screen is
// asked of it and brought back to the tab the list is in.
void ConditionForm::PlacePicker() {
	bool shown = pickerOpen && targetBox && targetBox->IsActive();
	picker->SetActive(shown);
	if (!shown)
		return;
	unsigned int rowCount = (std::min)((unsigned int)pickerWords.size(),
		(unsigned int)CF_PICKER_ROWS);
	unsigned int height = (std::max)(rowCount, 1u) * picker->GetRowHeight();
	unsigned int boxX = targetBox->GetX() - tab->GetX();
	unsigned int boxY = targetBox->GetY() - tab->GetY();
	unsigned int screenBelow = targetBox->GetY() + targetBox->GetYSize() + CF_PICKER_DROP;
	picker->SetBaseX(boxX);
	if (screenBelow + height + CF_PICKER_DROP > Hook::GetScreenHeight() &&
			boxY >= height + CF_PICKER_DROP)
		picker->SetBaseY(boxY - CF_PICKER_DROP - height);
	else
		picker->SetBaseY(boxY + targetBox->GetYSize() + CF_PICKER_DROP);
	picker->SetSize(targetBox->GetXSize(), height);
}

// ---------------------------------------------------------------------------
// Each frame

void ConditionForm::Sync(const std::vector<ItemNames::Entry>& offered) {
	entries = &offered;

	if (wantAddStat) {
		wantAddStat = false;
		EnsureStats(statCount + 1);
		ClearStat(*stats[statCount]);
		statCount++;
	}
	int removed = wantRemoveStat;
	wantRemoveStat = -1;
	if (removed >= 0 && removed < (int)statCount) {
		ClosePicker();
		for (unsigned int i = (unsigned int)removed; i + 1 < statCount; i++)
			CopyStat(*stats[i], *stats[i + 1]);
		statCount--;
		// The row that is now first is an alternative to nothing.
		if (statCount > 0)
			stats[0]->orPrevious = false;
	}
	int joined = wantJoinStat;
	wantJoinStat = -1;
	if (joined > 0 && joined < (int)statCount)
		stats[joined]->orPrevious = !stats[joined]->orPrevious;

	for (unsigned int i = 0; i < statCount; i++) {
		const char* said = i == 0 ? "Has" : stats[i]->orPrevious ? "or" : "and";
		if (stats[i]->join->GetText().compare(said) != 0)
			stats[i]->join->SetText("%s", said);
	}
	if (problemText->GetText() != problem)
		problemText->SetText("%s", problem.c_str());

	UpdatePicker();
	ShowSummaries();
}

unsigned int ConditionForm::NaturalLabelWidth() {
	Texthook* labels[] = { itemsLabel, notItemsLabel, qualityLabel, gradeLabel, etherealLabel,
		identifiedLabel, runewordLabel, makeLabel, sockets.label, level.label, rune.label,
		gem.label, gemTypeLabel, gameLabel, filter.label, character.label, difficultyLabel,
		moreLabel };
	unsigned int width = 0;
	for (Texthook* label : labels)
		width = (std::max)(width, label->GetXSize() + MAP_ICON_LABEL_GAP);
	return width;
}

// The rows are laid out again only when what there is to lay out has changed:
// the box switches what is in it on and off as it scrolls, and a row laid out
// afresh every frame would be switched off under a click.
void ConditionForm::Layout(bool shown, unsigned int x, unsigned int y, unsigned int width,
		unsigned int height, unsigned int labelWidth, unsigned int sections) {
	box->SetActive(shown);
	if (!shown) {
		ClosePicker();
		return;
	}
	box->SetBaseX(x);
	box->SetBaseY(y);
	box->SetSize(width, height);

	std::string wanted = std::to_string(width) + "/" + std::to_string(labelWidth) + "/" +
		std::to_string(sections) + "/" + std::to_string(statCount);
	for (unsigned int i = 0; i < statCount; i++)
		wanted += ":" + std::to_string(ParamOf(*stats[i]));
	if (wanted != laidOut) {
		laidOut = wanted;

		unsigned int contentWidth = box->GetContentWidth();
		unsigned int controlWidth = contentWidth > labelWidth ? contentWidth - labelWidth : 0;
		std::set<Hook*> placed;
		unsigned int row = 0, rowY = 0;
		box->ClearRows();

		auto next = [&]() {
			row = box->AddRow(CF_ROW_HEIGHT);
			rowY = box->GetRowY(row);
		};
		auto put = [&](Hook* hook, unsigned int at) {
			hook->SetBaseX(at);
			hook->SetBaseY(MapIconhook::RowY(rowY, hook));
			box->AddToRow(row, hook);
			placed.insert(hook);
		};
		auto labelled = [&](Texthook* label, Hook* control) {
			next();
			put(label, 0);
			put(control, labelWidth);
		};
		auto boxed = [&](Texthook* label, Inputhook* input) {
			input->SetXSize(controlWidth);
			labelled(label, input);
		};
		auto bounded = [&](Bounds& bounds) {
			labelled(bounds.label, bounds.min);
			unsigned int at = labelWidth + bounds.min->GetXSize() + CF_GAP;
			put(bounds.to, at);
			put(bounds.max, at + bounds.to->GetXSize() + CF_GAP);
		};

		if (sections & ItemRows) {
			boxed(itemsLabel, itemsBox);
			boxed(notItemsLabel, notItemsBox);
			labelled(qualityLabel, qualityBox);
			next();
			put(gradeLabel, 0);
			unsigned int at = labelWidth;
			for (Checkhook* check : gradeChecks) {
				put(check, at);
				at += check->GetXSize() + CF_CHECK_GAP;
			}
			labelled(etherealLabel, etherealBox);
			labelled(identifiedLabel, identifiedBox);
			bounded(sockets);
			bounded(level);
		}

		if (sections & StatRows) {
			for (unsigned int i = 0; i < statCount; i++) {
				StatWidget& widget = *stats[i];
				// The stat, with what takes the row out at the end of its line.
				unsigned int removeWidth = widget.remove->GetXSize();
				next();
				put(widget.join, 0);
				widget.kind->SetXSize(controlWidth > removeWidth + CF_GAP ?
					controlWidth - removeWidth - CF_GAP : 0);
				put(widget.kind, labelWidth);
				put(widget.remove, contentWidth > removeWidth ? contentWidth - removeWidth : 0);

				// Which of them, for a stat there are several of.
				switch (ParamOf(widget)) {
				case ConditionStats::TabParam:
					next();
					put(widget.tab, labelWidth);
					break;
				case ConditionStats::ClassParam:
					next();
					put(widget.classes, labelWidth);
					break;
				case ConditionStats::SkillParam:
					next();
					widget.skillBox->SetXSize(controlWidth);
					put(widget.skillBox, labelWidth);
					break;
				case ConditionStats::NumberParam:
					next();
					put(widget.numberBox, labelWidth);
					break;
				case ConditionStats::NoParam:
					break;
				default:
					next();
					if (ParamOf(widget) == SumParam) {
						widget.sumBox->SetXSize(controlWidth);
						put(widget.sumBox, labelWidth);
					} else {
						widget.rawBox->SetXSize(controlWidth);
						put(widget.rawBox, labelWidth);
					}
					break;
				}

				// And how much of it.
				next();
				put(widget.op, labelWidth);
				put(widget.value, labelWidth + widget.op->GetXSize() + CF_GAP);
			}
			next();
			put(addStat, labelWidth);
		}

		if (sections & ItemRows) {
			labelled(runewordLabel, runewordBox);
			labelled(makeLabel, makeBox);
			bounded(rune);
			bounded(gem);
			labelled(gemTypeLabel, gemTypeBox);
		}

		if (sections & GameRows) {
			labelled(gameLabel, gameBox);
			bounded(filter);
			bounded(character);
			labelled(difficultyLabel, difficultyBox);
		}

		if (sections & MoreRow) {
			boxed(moreLabel, moreBox);
			next();
			put(problemText, labelWidth);
		}

		// Whatever has no row now is put away: the box only sees to what is in
		// one of its rows.
		for (Hook* hook : all)
			if (!placed.count(hook))
				hook->SetActive(false);

		// Shown for something else than it was, it starts from its top.
		if (sections != laidOutSections) {
			laidOutSections = sections;
			box->SetScrollRow(0);
		}
	}
	PlacePicker();
}

bool ConditionForm::OnAddStatClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ConditionForm*)self)->wantAddStat = true;
	return true;
}

bool ConditionForm::OnRemoveStatClicked(bool up, Hook* hook, void* widget) {
	StatWidget* clicked = (StatWidget*)widget;
	if (up)
		clicked->form->wantRemoveStat = (int)clicked->index;
	return true;
}

bool ConditionForm::OnJoinStatClicked(bool up, Hook* hook, void* widget) {
	StatWidget* clicked = (StatWidget*)widget;
	if (up)
		clicked->form->wantJoinStat = (int)clicked->index;
	return true;
}
