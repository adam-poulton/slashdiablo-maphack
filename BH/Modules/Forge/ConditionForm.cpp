#include "ConditionForm.h"
#include <algorithm>
#include "ForgeControls.h"
#include "FormPage.h"
#include "../Item/ConditionStats.h"
#include "../../StatDescriptions.h"
#include "../../StringUtil.h"
#include "../../Drawing/Atoms/Dividerhook.h"
#include "../../Drawing/Layout/Flexhook.h"
#include "../../Drawing/Molecules/Buttonhook/Buttonhook.h"
#include "../../Drawing/Molecules/Choicehook.h"
#include "../../Drawing/Organisms/Listhook/Listhook.h"
#include "../../Drawing/Organisms/MapIconhook/MapIconhook.h"
#include "../../Drawing/Organisms/Popups.h"

using namespace Drawing;
using namespace ForgeControls;
using ConditionBuilder::Kind;
using ConditionBuilder::Node;

#define CF_GAP				Tokens::Space::S
#define CF_CHECK_GAP		Tokens::Space::M
#define CF_LINK_GAP			Tokens::Space::L
#define CF_INPUT_MIN		130

// How far the rows of a list are set in under its head, and where in that the
// line down them is drawn.
#define CF_INSET			Tokens::Space::L
#define CF_GUIDE_AT			5

// How far under what opens it the menu of kinds hangs.
#define CF_MENU_DROP		2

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
	const char* const ListLabels[] = { "All", "Any" };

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
	const unsigned int NoParamShown = (unsigned int)-1;

	// The kinds the menu offers, the commonest first: of a condition, and of an
	// item being described, which is not asked what game it is in.
	const Kind AskKinds[] = {
		ConditionBuilder::Items, ConditionBuilder::NotItems, ConditionBuilder::Quality,
		ConditionBuilder::Stat, ConditionBuilder::Grade, ConditionBuilder::Ethereal,
		ConditionBuilder::Sockets, ConditionBuilder::Identified, ConditionBuilder::ItemLevel,
		ConditionBuilder::Runeword, ConditionBuilder::Make, ConditionBuilder::Fools,
		ConditionBuilder::Rune, ConditionBuilder::GemGrade, ConditionBuilder::GemType,
		ConditionBuilder::GameType, ConditionBuilder::Difficulty, ConditionBuilder::CharClass,
		ConditionBuilder::CharLevel, ConditionBuilder::FilterLevel, ConditionBuilder::Written,
	};
	const Kind DescribeKinds[] = {
		ConditionBuilder::Items, ConditionBuilder::Quality, ConditionBuilder::Grade,
		ConditionBuilder::Ethereal, ConditionBuilder::Sockets, ConditionBuilder::Identified,
		ConditionBuilder::ItemLevel, ConditionBuilder::Runeword, ConditionBuilder::Make,
		ConditionBuilder::Rune, ConditionBuilder::GemGrade, ConditionBuilder::GemType,
	};

	const char* const EmptyText[] = {
		"Every item. Add a condition to narrow it down.",
		"Any item. Add what the item is.",
	};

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

	// The factories make a control put away. A control of the form is always
	// there, and the row it is on is what comes and goes.
	template <class Control> Control* Shown(Control* control) {
		control->SetActive(true);
		return control;
	}

	// The label of a row whose range runs backwards is in the colour of a
	// problem, which the panel's status line names.
	void MarkBackwards(Texthook* label, int min, int max) {
		TextColor wanted = ConditionRows::Backwards(min, max) ? Tokens::Text::Danger :
			Tokens::Text::Label;
		if (label->GetColor() != wanted)
			label->SetColor(wanted);
	}
}

ConditionForm::ConditionForm(HookGroup* tab, FormPage* page, Use use) : tab(tab), page(page),
		use(use), top(NULL), emptyRow(NULL), generation(1), reveal(NULL), labelWidth(0),
		choiceWidth(0), wantMenu(NULL), wantAddTo(NULL), wantAddKind(-1), wantAddList(NULL),
		wantRemove(NULL), menu(NULL), entries(NULL), picker(NULL), pickerOpen(false),
		pickClicked(-1), target(NoTarget), targetLine(NULL), targetBox(NULL) {
	for (int kind = 0; kind < ConditionBuilder::KindCount; kind++) {
		labelWidth = (std::max)(labelWidth, (unsigned int)Texthook::GetTextSize(
			ConditionBuilder::KindLabel((Kind)kind), Tokens::Type::Body).x + MAP_ICON_LABEL_GAP);
		if (ConditionBuilder::ShapeOf((Kind)kind) == ConditionBuilder::OneOf)
			choiceWidth = (std::max)(choiceWidth, ComboWidth(ConditionBuilder::Options((Kind)kind)));
	}

	emptyRow = page->MakeRow();
	Texthook* said = emptyRow->Add(Shown(FieldLabel(emptyRow->GetContent(), EmptyText[use])));
	said->SetColor(Tokens::Text::Muted);

	menu = new Menuhook(tab->GetVisibility());
	top = MakeList(NULL, false);
	loaded = ReadLine(*top);
}

void ConditionForm::BuildPicker() {
	picker = new Listhook(tab, 0, 0, 0, 0);
	picker->SetOnRowClicked([this](int row) { pickClicked = row; });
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
// Rows

bool ConditionForm::Alive(const Line* line) const {
	return line && std::find(lines.begin(), lines.end(), line) != lines.end();
}

ConditionForm::Line* ConditionForm::NewLine(Line* parent, bool list) {
	Line* line = new Line();
	line->form = this;
	line->parent = parent;
	line->list = list;
	// The rows of the list at the top start where its head does.
	line->inset = !parent ? 0 : parent->inset + (parent->parent ? 1 : 0);
	line->kind = ConditionBuilder::Written;
	line->row = page->MakeRow();
	line->label = NULL;
	line->anyIndex = 0;
	line->addLink = NULL;
	line->wordsBox = NULL;
	line->wordsShown = "\n";
	line->choiceIndex = 0;
	for (bool& each : line->grade)
		each = false;
	line->minBox = line->maxBox = NULL;
	line->minStep = line->maxStep = NULL;
	line->minIndex = line->maxIndex = line->seenMin = line->seenMax = 0;
	line->tab = line->classes = NULL;
	line->skillBox = line->numberBox = line->sumBox = line->rawBox = line->value = NULL;
	line->kindIndex = line->opIndex = line->tabIndex = line->classIndex = 0;
	line->skill = 0;
	line->sumShown = "\n";
	line->paramShown = NoParamShown;
	line->textBox = NULL;
	lines.push_back(line);
	AddGuides(*line);
	return line;
}

// A line down the left of the row for each list it is set in under, which the
// rows of one list carry on from one to the next.
void ConditionForm::AddGuides(Line& line) {
	for (unsigned int i = 0; i < line.inset; i++) {
		line.row->AddSpace(CF_GUIDE_AT);
		line.row->AddDivider();
		line.row->AddSpace(CF_INSET - CF_GUIDE_AT - DIVIDER_WIDTH);
	}
}

void ConditionForm::AddRemove(Line& line) {
	Line* removed = &line;
	Buttonhook* button = line.row->Add(new Buttonhook(line.row->GetContent(), 0, 0,
		Tokens::Size::Control, Icons::Close));
	button->SetVariant(Buttonhook::Tertiary);
	button->SetOnClick([this, removed]() { wantRemove = removed; });
}

// The head of a list: whether all of it is asked or any of it, and what adds
// to it. The list at the top cannot be taken out, and starts with what the rows
// under it are of; one that describes an item is only ever all of what it says.
ConditionForm::Line* ConditionForm::MakeList(Line* parent, bool any) {
	Line* line = NewLine(parent, true);
	line->anyIndex = any ? 1 : 0;
	Flexhook* row = line->row;
	HookGroup* on = row->GetContent();
	if (!parent)
		line->label = row->Add(Shown(FieldLabel(on, use == Describes ? "Item" : "Match")));
	if (use == Asks) {
		row->Add(new Segmentedhook(on, 0, 0, &line->anyIndex, Labels(ListLabels, 2)));
		row->AddSpace(CF_LINK_GAP);
	}
	line->addLink = row->Add(Shown(Link(on, "+ Condition", [this, line]() { wantMenu = line; })));
	if (use == Asks) {
		row->AddSpace(CF_LINK_GAP);
		row->Add(Shown(Link(on, "+ Group", [this, line]() { wantAddList = line; })));
	}
	if (parent) {
		row->AddSpace(CF_GAP, 1);
		AddRemove(*line);
	}
	return line;
}

ConditionForm::Line* ConditionForm::MakeTerm(Line* parent, Kind kind) {
	typedef Flexhook::Rule Rule;
	Line* line = NewLine(parent, false);
	line->kind = kind;
	Flexhook* row = line->row;
	HookGroup* on = row->GetContent();
	line->label = row->Add(Shown(FieldLabel(on, ConditionBuilder::KindLabel(kind))));

	auto box = [&](Flexhook* in, unsigned int width, const char* hint, Rule rule) {
		Inputhook* made = in->Add(Shown(Box(in->GetContent(), width, hint)), rule);
		line->boxes.push_back(made);
		return made;
	};
	auto between = [&]() {
		row->AddSpace(CF_GAP);
		Texthook* to = row->Add(Shown(FieldLabel(on, "to")));
		to->SetColor(Tokens::Text::Muted);
		row->AddSpace(CF_GAP);
	};

	// What takes the row out is at its far end, past whatever room is left.
	bool fills = false;
	switch (ConditionBuilder::ShapeOf(kind)) {
	case ConditionBuilder::Names:
		line->wordsBox = box(row, CF_INPUT_MIN,
			kind == ConditionBuilder::NotItems ? "No item left out" : "Any item", Rule::Grow());
		// What it shows at rest is what was picked, not something to search for.
		line->wordsBox->SetClearOnFocus(true);
		fills = true;
		break;
	case ConditionBuilder::OneOf:
		row->Add(Shown(Combo(on, choiceWidth, &line->choiceIndex, ConditionBuilder::Options(kind))),
			Rule::Kept());
		break;
	case ConditionBuilder::Grades:
		for (int i = 0; i < 3; i++) {
			if (i > 0)
				row->AddSpace(CF_CHECK_GAP);
			row->Add(Shown(Check(on, &line->grade[i], GradeLabels[i])));
		}
		break;
	case ConditionBuilder::Range: {
		unsigned int width = NumberWidth(ConditionBuilder::Digits(kind), "Any");
		line->minBox = box(row, width, "Any", Rule::Kept());
		line->minBox->SetSelectOnFocus(true);
		between();
		line->maxBox = box(row, width, "Any", Rule::Kept());
		line->maxBox->SetSelectOnFocus(true);
		break;
	}
	case ConditionBuilder::Steps: {
		std::vector<std::string> steps = ConditionBuilder::StepLabels(kind);
		unsigned int width = ComboWidth(steps);
		line->minStep = row->Add(Shown(Combo(on, width, &line->minIndex, steps)), Rule::Kept());
		between();
		line->maxStep = row->Add(Shown(Combo(on, width, &line->maxIndex, steps)), Rule::Kept());
		break;
	}
	case ConditionBuilder::Number: {
		std::vector<std::string> kinds, tabs, classes;
		for (const ConditionStats::Kind& each : ConditionStats::Kinds())
			kinds.push_back(each.label);
		kinds.push_back(SumLabel);
		kinds.push_back(AsWrittenLabel);
		for (const ConditionStats::Choice& choice : ConditionStats::Tabs())
			tabs.push_back(choice.label);
		for (const ConditionStats::Choice& choice : ConditionStats::Classes())
			classes.push_back(choice.label);

		// The stat, which of them for a stat there are several of, and how much
		// of it: side by side where the page is wide enough, and otherwise each
		// under the last. Whichever of the middle ones the stat picked asks for
		// is shown, the rest being put away.
		Flexhook* stat = row->Add(new Flexhook(on, Flexhook::Row),
			Rule::Grow().Aligned(Flex::AlignStart));
		stat->SetWrap(true, MAP_ICON_ROW_HEIGHT);
		stat->SetGap(CF_GAP);
		stat->SetTextLine(MAP_ICON_ROW_TEXT_TOP);
		HookGroup* in = stat->GetContent();
		stat->Add(Shown(Combo(in, CF_INPUT_MIN, &line->kindIndex, kinds)),
			Rule::Grow(1, CF_INPUT_MIN));
		line->tab = stat->Add(Combo(in, ComboWidth(tabs), &line->tabIndex, tabs), Rule::Kept());
		line->classes = stat->Add(Combo(in, ComboWidth(classes), &line->classIndex, classes),
			Rule::Kept());
		line->skillBox = box(stat, CF_INPUT_MIN, "Which skill", Rule::Grow(1, CF_INPUT_MIN));
		line->skillBox->SetClearOnFocus(true);
		line->numberBox = box(stat, NumberWidth(CF_NUMBER_DIGITS, "Number"), "Number", Rule::Kept());
		line->numberBox->SetSelectOnFocus(true);
		line->sumBox = box(stat, CF_INPUT_MIN, "Which stats", Rule::Grow(1, CF_INPUT_MIN));
		line->sumBox->SetClearOnFocus(true);
		line->rawBox = box(stat, CF_INPUT_MIN, "As BH.cfg names it", Rule::Grow(1, CF_INPUT_MIN));
		stat->Add(Shown(Combo(in, ComboWidth(Labels(OpLabels, 3)), &line->opIndex,
			Labels(OpLabels, 3))), Rule::Kept());
		line->value = box(stat, NumberWidth(CF_VALUE_DIGITS, "How many"), "How many", Rule::Kept());
		line->value->SetSelectOnFocus(true);
		ShowParam(*line);
		fills = true;
		break;
	}
	default:
		line->textBox = box(row, CF_INPUT_MIN, "As BH.cfg writes it", Rule::Grow());
		fills = true;
		break;
	}
	row->AddSpace(CF_GAP, fills ? 0 : 1);
	AddRemove(*line);
	return line;
}

void ConditionForm::Free(Line* line) {
	if (targetLine == line)
		ClosePicker();
	while (!line->children.empty()) {
		Free(line->children.back());
		line->children.pop_back();
	}
	lines.erase(std::remove(lines.begin(), lines.end(), line), lines.end());
	if (reveal == line)
		reveal = NULL;
	page->Destroy(line->row);
	delete line;
}

// ---------------------------------------------------------------------------
// Stats

// What the stat's row needs said besides the stat: a ConditionStats::Param, or
// one of the two that come after them.
unsigned int ConditionForm::ParamOf(const Line& line) const {
	const std::vector<ConditionStats::Kind>& kinds = ConditionStats::Kinds();
	if (line.kindIndex == kinds.size())
		return SumParam;
	if (line.kindIndex > kinds.size())
		return WrittenParam;
	return kinds[line.kindIndex].param;
}

void ConditionForm::ShowParam(Line& line) {
	unsigned int param = ParamOf(line);
	if (param == line.paramShown)
		return;
	line.paramShown = param;
	bool written = param != ConditionStats::NoParam && param != ConditionStats::TabParam &&
		param != ConditionStats::ClassParam && param != ConditionStats::SkillParam &&
		param != ConditionStats::NumberParam && param != SumParam;
	line.tab->SetActive(param == ConditionStats::TabParam);
	line.classes->SetActive(param == ConditionStats::ClassParam);
	line.skillBox->SetActive(param == ConditionStats::SkillParam);
	line.numberBox->SetActive(param == ConditionStats::NumberParam);
	line.sumBox->SetActive(param == SumParam);
	line.rawBox->SetActive(written);
	generation++;
}

void ConditionForm::ClearStat(Line& line) {
	line.kindIndex = line.tabIndex = line.classIndex = 0;
	line.opIndex = AtLeast;
	line.skill = 0;
	line.sumWords.clear();
	line.sumShown = "\n";
	line.value->Clear();
	line.numberBox->Clear();
	line.rawBox->Clear();
}

void ConditionForm::LoadStat(Line& line, const ConditionRows::StatRow& row) {
	ClearStat(line);

	const unsigned int asWritten = (unsigned int)ConditionStats::Kinds().size() + 1;
	unsigned int kind = 0;
	int param = 0;
	if (ConditionStats::Split(row.what, kind, param)) {
		line.kindIndex = kind;
		switch (ConditionStats::Kinds()[kind].param) {
		case ConditionStats::TabParam: {
			const std::vector<ConditionStats::Choice>& tabs = ConditionStats::Tabs();
			for (unsigned int i = 0; i < tabs.size(); i++)
				if (tabs[i].number == param)
					line.tabIndex = i;
			// A tab with no name here is kept as it was written.
			if (tabs[line.tabIndex].number != param) {
				line.kindIndex = asWritten;
				FillBox(line.rawBox, row.what);
			}
			break;
		}
		case ConditionStats::ClassParam: {
			const std::vector<ConditionStats::Choice>& classes = ConditionStats::Classes();
			for (unsigned int i = 0; i < classes.size(); i++)
				if (classes[i].number == param)
					line.classIndex = i;
			if (classes[line.classIndex].number != param) {
				line.kindIndex = asWritten;
				FillBox(line.rawBox, row.what);
			}
			break;
		}
		case ConditionStats::SkillParam:
			line.skill = param;
			break;
		case ConditionStats::NumberParam:
			WriteNumber(line.numberBox, param, -1);
			break;
		default:
			break;
		}
	} else if (ConditionStats::SplitSum(row.what, line.sumWords)) {
		line.kindIndex = (unsigned int)ConditionStats::Kinds().size();
	} else {
		line.kindIndex = asWritten;
		FillBox(line.rawBox, row.what);
	}

	// More than nineteen is shown as at least twenty.
	if (row.op == '>') {
		line.opIndex = AtLeast;
		WriteNumber(line.value, row.value + 1, -1);
	} else {
		line.opIndex = row.op == '=' ? Exactly : LessThan;
		WriteNumber(line.value, row.value, -1);
	}
}

// False for a row that does not say enough yet to be asked: no number, or no
// stat written out.
bool ConditionForm::ReadStat(Line& line, ConditionRows::StatRow& row) {
	int value = ReadNumber(line.value, CF_VALUE_DIGITS, -1);
	if (value < 0)
		return false;

	const std::vector<ConditionStats::Kind>& kinds = ConditionStats::Kinds();
	std::string what;
	if (line.kindIndex == kinds.size()) {
		// One stat is not a sum.
		if (line.sumWords.size() < 2)
			return false;
		for (const std::string& word : line.sumWords)
			what += (what.empty() ? "" : "+") + word;
	} else if (line.kindIndex > kinds.size()) {
		what = Trim(line.rawBox->GetText());
		ConditionRows::StatRow asked;
		if (!ConditionRows::IsComparison(what + "=0", asked))
			return false;
	} else {
		int param = 0;
		switch (kinds[line.kindIndex].param) {
		case ConditionStats::TabParam:
			param = ConditionStats::Tabs()[line.tabIndex].number;
			break;
		case ConditionStats::ClassParam:
			param = ConditionStats::Classes()[line.classIndex].number;
			break;
		case ConditionStats::SkillParam:
			param = line.skill;
			break;
		case ConditionStats::NumberParam:
			param = ReadNumber(line.numberBox, CF_NUMBER_DIGITS, -1);
			if (param < 0)
				return false;
			break;
		default:
			break;
		}
		what = ConditionStats::Join(line.kindIndex, param);
	}

	row.what = what;
	row.orPrevious = false;
	switch (line.opIndex) {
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

// A range loaded backwards is shown as it was written, and put in order as soon
// as either end of it is picked.
void ConditionForm::KeepInOrder(Line& line) {
	unsigned int min = line.minStep->GetSelectedIndex(), max = line.maxStep->GetSelectedIndex();
	if (min != line.seenMin || max != line.seenMax) {
		ConditionRows::KeepInOrder(min, max, min != line.seenMin);
		line.minStep->SetSelectedIndex(min);
		line.maxStep->SetSelectedIndex(max);
	}
	line.seenMin = min;
	line.seenMax = max;
}

// ---------------------------------------------------------------------------
// Filling and reading

void ConditionForm::LoadTerm(Line& line, const Node& node) {
	Node asked = node;
	int* min = NULL;
	int* max = NULL;
	switch (ConditionBuilder::ShapeOf(line.kind)) {
	case ConditionBuilder::Names:
		line.words = ItemNames::Words(ConditionBuilder::Words(asked));
		break;
	case ConditionBuilder::OneOf:
		line.choiceIndex = ConditionBuilder::Chosen(asked);
		break;
	case ConditionBuilder::Grades:
		for (int i = 0; i < 3; i++)
			line.grade[i] = (asked.asks.grades & (1u << i)) != 0;
		break;
	case ConditionBuilder::Range:
		if (ConditionBuilder::Ends(asked, min, max)) {
			WriteNumber(line.minBox, *min, ConditionRows::NoBound);
			WriteNumber(line.maxBox, *max, ConditionRows::NoBound);
		}
		break;
	case ConditionBuilder::Steps:
		if (ConditionBuilder::Ends(asked, min, max)) {
			line.minIndex = line.seenMin = *min == ConditionRows::NoBound ? 0 : (unsigned int)*min;
			line.maxIndex = line.seenMax = *max == ConditionRows::NoBound ? 0 : (unsigned int)*max;
		}
		break;
	case ConditionBuilder::Number:
		if (!asked.asks.stats.empty())
			LoadStat(line, asked.asks.stats[0]);
		ShowParam(line);
		break;
	default:
		FillBox(line.textBox, asked.asks.more);
		break;
	}
}

ConditionForm::Line* ConditionForm::Build(Line* parent, const Node& node) {
	if (node.type == Node::Term) {
		Line* term = MakeTerm(parent, node.kind);
		LoadTerm(*term, node);
		return term;
	}
	Line* list = MakeList(parent, node.type == Node::Any);
	for (const Node& child : node.children)
		list->children.push_back(Build(list, child));
	return list;
}

Node ConditionForm::ReadLine(Line& line) {
	if (line.list) {
		Node list = ConditionBuilder::NewList(line.anyIndex == 1 ? Node::Any : Node::All);
		for (Line* child : line.children)
			list.children.push_back(ReadLine(*child));
		return list;
	}

	Node term = ConditionBuilder::NewTerm(line.kind);
	int* min = NULL;
	int* max = NULL;
	switch (ConditionBuilder::ShapeOf(line.kind)) {
	case ConditionBuilder::Names:
		ConditionBuilder::Words(term) = ItemNames::Joined(line.words);
		break;
	case ConditionBuilder::OneOf:
		ConditionBuilder::Choose(term, line.choiceIndex);
		break;
	case ConditionBuilder::Grades:
		for (int i = 0; i < 3; i++)
			if (line.grade[i])
				term.asks.grades |= 1u << i;
		break;
	case ConditionBuilder::Range:
		if (ConditionBuilder::Ends(term, min, max)) {
			unsigned int digits = ConditionBuilder::Digits(line.kind);
			*min = ReadNumber(line.minBox, digits, ConditionRows::NoBound);
			*max = ReadNumber(line.maxBox, digits, ConditionRows::NoBound);
		}
		break;
	case ConditionBuilder::Steps:
		if (ConditionBuilder::Ends(term, min, max)) {
			*min = line.minIndex == 0 ? ConditionRows::NoBound : (int)line.minIndex;
			*max = line.maxIndex == 0 ? ConditionRows::NoBound : (int)line.maxIndex;
		}
		break;
	case ConditionBuilder::Number: {
		ConditionRows::StatRow row;
		if (ReadStat(line, row))
			term.asks.stats.push_back(row);
		break;
	}
	default:
		term.asks.more = Trim(line.textBox->GetText());
		break;
	}
	return term;
}

void ConditionForm::Load(const std::string& condition) {
	Close();
	wantMenu = wantAddTo = wantAddList = wantRemove = NULL;
	wantAddKind = -1;
	Free(top);
	top = Build(NULL, ConditionBuilder::Read(condition));
	loaded = ReadLine(*top);
	generation++;
}

bool ConditionForm::Collect(std::string& condition) {
	Node now = ReadLine(*top);
	if (now == loaded)
		return false;
	loaded = now;
	condition = ConditionBuilder::Write(now);
	return true;
}

ConditionRows::Rows ConditionForm::Rows() {
	return ConditionRows::Read(ConditionBuilder::Write(ReadLine(*top)));
}

void ConditionForm::Close() {
	if (picker)
		ClosePicker();
	menu->Close();
	for (Line* line : lines)
		for (Inputhook* box : line->boxes)
			box->SetFocused(false);
}

bool ConditionForm::OverlayOpen() const {
	return pickerOpen || menu->IsOpen();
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
	return which == SumTarget ? targetLine->sumWords : targetLine->words;
}

// What a box that names things says while it is not being searched in: the
// names, or as many of them as the box has room for and a count of the rest.
void ConditionForm::ShowSummaries() {
	static const std::vector<ItemNames::Entry> none;
	for (Line* line : lines) {
		bool open = pickerOpen && targetLine == line;
		if (line->wordsBox && !open) {
			std::string said = ItemNames::Summary(entries ? *entries : none, line->words,
				line->wordsBox->GetCharacterLimit());
			if (said != line->wordsShown) {
				line->wordsShown = said;
				FillBox(line->wordsBox, said);
			}
		}
		if (!line->value)
			continue;
		// A skill's box says the skill it holds, by name once the game's tables
		// are there to name it.
		if (!(open && target == SkillTarget)) {
			std::string name = SkillName(line->skill);
			ShowText(line->skillBox, name.empty() ? "Skill " + std::to_string(line->skill) : name);
		}
		// And a sum's box the stats it adds.
		if (!(open && target == SumTarget)) {
			std::string sum = SumSaid(line->sumWords, line->sumBox->GetCharacterLimit());
			if (sum != line->sumShown) {
				line->sumShown = sum;
				FillBox(line->sumBox, sum);
			}
		}
	}
}

void ConditionForm::OpenPicker(Target which, Line* line, Inputhook* opened) {
	pickerOpen = true;
	target = which;
	targetLine = line;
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
		for (const Skill& skill : skills)
			if (needle.empty() || skill.search.find(needle) != std::string::npos)
				add(std::string(), skill.number, skill.name, skill.number == targetLine->skill);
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
	// A click not yet acted on was on a row that is no longer there.
	pickClicked = -1;
	picker->SetRows(listed);
	picker->SetScrollTop(0);
}

// An item is ticked or unticked, and any number of them can be. A skill is the
// one skill its row asks about, so picking it is the end of picking.
void ConditionForm::TakePick(int row) {
	if (row < 0 || row >= (int)pickerWords.size())
		return;
	if (target == SkillTarget) {
		if (pickerSkills[row] < 0)
			return;
		targetLine->skill = pickerSkills[row];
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
	targetBox->SetFocused(false);
	targetBox->Clear();
	targetLine->wordsShown = targetLine->sumShown = "\n";
	target = NoTarget;
	targetLine = NULL;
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
	Line* wantedLine = NULL;
	Inputhook* wantedBox = NULL;
	auto typedIn = [](Inputhook* box) { return box && box->IsActive() && box->IsFocused(); };
	for (Line* line : lines) {
		if (wanted != NoTarget)
			break;
		wantedLine = line;
		if (typedIn(line->wordsBox)) {
			wanted = WordsTarget;
			wantedBox = line->wordsBox;
		} else if (typedIn(line->skillBox)) {
			wanted = SkillTarget;
			wantedBox = line->skillBox;
		} else if (typedIn(line->sumBox)) {
			wanted = SumTarget;
			wantedBox = line->sumBox;
		}
	}

	// A tick arrives on the release, by which time the press has taken the caret
	// out of the box.
	int clicked = pickClicked;
	pickClicked = -1;
	if (clicked >= 0 && pickerOpen) {
		picker->ClearSelection();
		TakePick(clicked);
	} else if (wanted != NoTarget) {
		if (!pickerOpen || wantedBox != targetBox) {
			ClosePicker();
			OpenPicker(wanted, wantedLine, wantedBox);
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
	bool shown = pickerOpen && targetBox->IsActive();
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

void ConditionForm::PlaceOverlays(bool shown) {
	if (shown) {
		PlacePicker();
		return;
	}
	ClosePicker();
	menu->Close();
}

// ---------------------------------------------------------------------------
// Each frame

// The kinds there are to add, by what opens the menu. An item is described
// by one thing of a kind, so a kind it already has is not offered again.
void ConditionForm::OpenMenu(Line& list) {
	std::vector<MenuItem> choices;
	menuKinds.clear();
	const Kind* offered = use == Describes ? DescribeKinds : AskKinds;
	size_t count = use == Describes ? sizeof(DescribeKinds) / sizeof(DescribeKinds[0]) :
		sizeof(AskKinds) / sizeof(AskKinds[0]);
	for (size_t i = 0; i < count; i++) {
		bool held = false;
		if (use == Describes)
			for (Line* child : list.children)
				held = held || child->kind == offered[i];
		choices.push_back(MenuItem(ConditionBuilder::KindLabel(offered[i]), !held));
		menuKinds.push_back(offered[i]);
	}
	Line* into = &list;
	menu->OpenBy(list.addLink, CF_MENU_DROP, choices, [this, into](unsigned int choice) {
		if (choice < menuKinds.size()) {
			wantAddTo = into;
			wantAddKind = (int)menuKinds[choice];
		}
	});
}

// A row asked about may have gone since: the condition is loaded again whenever
// something else changes it.
void ConditionForm::DoRequests() {
	Line* opened = wantMenu;
	Line* into = wantAddTo;
	Line* listIn = wantAddList;
	Line* removed = wantRemove;
	int kind = wantAddKind;
	wantMenu = wantAddTo = wantAddList = wantRemove = NULL;
	wantAddKind = -1;

	if (Alive(opened) && opened->list)
		OpenMenu(*opened);

	Line* added = NULL;
	if (Alive(into) && into->list && kind >= 0 && kind < ConditionBuilder::KindCount) {
		added = MakeTerm(into, (Kind)kind);
		into->children.push_back(added);
	}
	// A list in a list of everything is most often the alternatives, and the
	// other way about.
	if (Alive(listIn) && listIn->list) {
		added = MakeList(listIn, listIn->anyIndex == 0);
		listIn->children.push_back(added);
	}
	if (added) {
		reveal = added;
		generation++;
	}

	if (Alive(removed) && removed->parent) {
		std::vector<Line*>& among = removed->parent->children;
		among.erase(std::remove(among.begin(), among.end(), removed), among.end());
		Free(removed);
		generation++;
	}
}

void ConditionForm::Sync(const std::vector<ItemNames::Entry>& offered) {
	entries = &offered;
	DoRequests();

	for (Line* line : lines) {
		if (line->list)
			continue;
		ConditionBuilder::Shape shape = ConditionBuilder::ShapeOf(line->kind);
		if (shape == ConditionBuilder::Steps)
			KeepInOrder(*line);
		if (shape == ConditionBuilder::Steps || shape == ConditionBuilder::Range) {
			Node term = ReadLine(*line);
			int* min = NULL;
			int* max = NULL;
			if (ConditionBuilder::Ends(term, min, max))
				MarkBackwards(line->label, *min, *max);
		}
		if (shape == ConditionBuilder::Number)
			ShowParam(*line);
	}

	UpdatePicker();
	ShowSummaries();
}

// A row set in under a list takes that much off its label's column, so that
// what every row asks starts in the one column, for as long as the label fits.
void ConditionForm::AddLine(Line& line, unsigned int width) {
	if (line.label) {
		unsigned int set = line.inset * CF_INSET;
		unsigned int least = line.label->GetNaturalXSize() + CF_GAP;
		line.row->SetRule(line.label, Flexhook::Rule::Fixed(
			(int)(std::max)(width > set ? width - set : 0, least)));
	}
	page->Add(line.row);
	for (Line* child : line.children)
		AddLine(*child, width);
}

void ConditionForm::AddRows(unsigned int width) {
	AddLine(*top, width);
	if (top->children.empty())
		page->Add(emptyRow);
	if (reveal)
		page->Reveal(reveal->row);
	reveal = NULL;
}
