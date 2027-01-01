#include "ConditionForm.h"
#include <algorithm>
#include "ForgeControls.h"
#include "FormPage.h"
#include "../Item/ConditionStats.h"
#include "../../StatDescriptions.h"
#include "../../StringUtil.h"
#include "../../Drawing/Atoms/Boxhook/Boxhook.h"
#include "../../Drawing/Layout/Flexhook.h"
#include "../../Drawing/Molecules/Buttonhook/Buttonhook.h"
#include "../../Drawing/Organisms/Listhook/Listhook.h"
#include "../../Drawing/Organisms/MapIconhook/MapIconhook.h"
#include "../../Drawing/Organisms/Popups.h"

using namespace Drawing;
using namespace ForgeControls;
using ConditionBuilder::Kind;
using ConditionBuilder::Node;
using ConditionBuilder::Path;
using ConditionBuilder::Place;

#define CF_GAP				Tokens::Space::S
#define CF_CHECK_GAP		Tokens::Space::S
#define CF_INPUT_MIN		130

// A box: clear space outside its edge, the edge, and as much again inside it.
// The controls of a row keep clear of the side of the box they end at, and those
// of a row in no box end in line with them. Each box in another is set in from it.
#define CF_BOX_CLEAR		Tokens::Space::XXS
#define CF_BOX_EDGE			1
#define CF_BOX_ROOM			(2 * CF_BOX_CLEAR + CF_BOX_EDGE)
#define CF_BOX_SIDE			Tokens::Space::XS
#define CF_BOX_INSET		Tokens::Space::XS

// How far under what opens it the menu of kinds hangs.
#define CF_MENU_DROP		2

// How many names a list under a box shows before it scrolls, how far under the
// box it hangs, clear of the panel it draws itself on, and how much taller than
// its text a row is, so one tick box does not sit against the next.
#define CF_PICKER_ROWS		9
#define CF_PICKER_DROP		5
#define CF_PICKER_PADDING	6

// The widest number a stat has, which the list of them keeps a column for.
#define CF_PICKER_NUMBER	"000"

// The digits a stat's value can have and how many its box is wide enough for, and
// the rows of skills.txt looked through for skills that have a name.
#define CF_VALUE_DIGITS		6
#define CF_VALUE_SHOWN		4
#define CF_SKILL_ROWS		400

namespace {
	const char* const GradeLabels[3] = { "Normal", "Exceptional", "Elite" };

	// What joins one row to the next, and what adds to a list joined so: to the
	// list at its foot, and beside one row of it.
	const char* Joint(bool all) { return all ? "and" : "or"; }
	const char* AddLabel(bool all) { return all ? "+ and..." : "+ or..."; }
	const char* SplitLabel(bool all) { return all ? "+ or" : "+ and"; }
	const char* const FirstLabel = "+ Condition";
	const char* const StatLabel = "+ Stat";

	// What the rows of an item's stats are labelled.
	const char* const StatsLabel = "Stats";

	const char* const EmptySaid = "Every item. Add a condition to narrow it down.";
	const char* const EmptyText = "Every item";

	// What a list of two is called in the menu of what can be added to one.
	const char* PairLabel(bool all) { return all ? "A choice of two" : "Two together"; }

	// What a number's box says with none in it: of a condition, and of a stat an item
	// has.
	const char* const AnyValue = "Any";
	const char* const NoValue = "0";

	// The widest common stat, which a dropdown of stats has room for.
	const char* const StatMeasured = "Lightning resistance";

	unsigned int TextWidth(const char* text) {
		return (unsigned int)Texthook::GetTextSize(text, Tokens::Type::Body).x;
	}

	// The room every row keeps for what puts something beside it: as wide
	// whichever it says, so what is ahead of it on one row is in line with what
	// is on the next.
	unsigned int SplitWidth() {
		return (std::max)(TextWidth(SplitLabel(true)), TextWidth(SplitLabel(false)));
	}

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
	const unsigned int SumParam = ConditionStats::StatParam + 1;
	const unsigned int WrittenParam = ConditionStats::StatParam + 2;
	const unsigned int NoParamShown = (unsigned int)-1;

	// The kinds a menu offers, the commonest first.
	const Kind MenuKinds[] = {
		ConditionBuilder::Items, ConditionBuilder::NotItems, ConditionBuilder::Quality,
		ConditionBuilder::Stat, ConditionBuilder::Grade, ConditionBuilder::Ethereal,
		ConditionBuilder::Sockets, ConditionBuilder::Identified, ConditionBuilder::ItemLevel,
		ConditionBuilder::Runeword, ConditionBuilder::Make, ConditionBuilder::Fools,
		ConditionBuilder::Rune, ConditionBuilder::GemGrade, ConditionBuilder::GemType,
		ConditionBuilder::GameType, ConditionBuilder::Difficulty, ConditionBuilder::CharClass,
		ConditionBuilder::CharLevel, ConditionBuilder::FilterLevel, ConditionBuilder::Written,
	};

	const char* const AsTextLabel = "As text";

	// The names of the stats a sum adds, with plus signs between them, or as
	// many of them as its box has room for and a count of the rest.
	std::string SumSaid(const std::vector<std::string>& words, Inputhook* box) {
		std::vector<std::string> names;
		for (const std::string& word : words)
			names.push_back(ConditionStats::Label(word, ConditionStats::Names()));
		return JoinToFit(names, " + ", [box](const std::string& said) { return box->Fits(said); });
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

// What is behind a row of each box it is in. A box is as many rows tall as it
// holds, and the page shows only those there is room for, so each row draws its
// own part: the sides, and the top or the foot where the box starts or ends with
// it. A box in a box is on the other of two tones from it.
class ConditionForm::Boxes : public Hook {
	private:
		Flexhook* row;
		unsigned int depth, opens;
		bool closes;

	public:
		Boxes(Flexhook* row) : Hook(row->GetContent(), 0, 0), row(row), depth(0), opens(0),
			closes(false) {}

		void Set(const Place& place) {
			Lock();
			depth = place.depth;
			opens = place.opens;
			closes = place.foot && place.depth > 0;
			Unlock();
		}

		unsigned int GetXSize() { return row->GetXSize(); }
		unsigned int GetYSize() { return row->GetYSize(); }

		void OnDraw() {
			if (!IsActive())
				return;
			Lock();
			for (unsigned int box = 0; box < depth; box++) {
				const unsigned int already = depth - opens;
				const bool starts = box >= already, ends = closes && box + 1 == depth;
				const unsigned int x = GetX() + box * CF_BOX_INSET;
				const unsigned int width = GetXSize() - 2 * box * CF_BOX_INSET;
				const unsigned int y = GetY() +
					(starts ? (box - already) * CF_BOX_ROOM + CF_BOX_CLEAR : 0);
				const unsigned int foot = GetY() + GetYSize() - (ends ? CF_BOX_CLEAR : 0);
				Boxhook::Draw(x, y, width, foot - y,
					box % 2 == 0 ? Tokens::Fill::Raised : Tokens::Fill::Base, BTNormal);
				Boxhook::Draw(x, y, CF_BOX_EDGE, foot - y, Tokens::Fill::Edge, BTNormal);
				Boxhook::Draw(x + width - CF_BOX_EDGE, y, CF_BOX_EDGE, foot - y, Tokens::Fill::Edge,
					BTNormal);
				if (starts)
					Boxhook::Draw(x, y, width, CF_BOX_EDGE, Tokens::Fill::Edge, BTNormal);
				if (ends)
					Boxhook::Draw(x, foot - CF_BOX_EDGE, width, CF_BOX_EDGE, Tokens::Fill::Edge, BTNormal);
			}
			Unlock();
		}
};

// A link of a row that is drawn while the row is the one in hand: under the
// mouse, with the keyboard on the link, or with the link's menu open. It keeps
// its room either way, so nothing moves as the mouse does.
class ConditionForm::RowLink : public Texthook {
	private:
		Flexhook* row;
		std::function<bool()> held;

	public:
		RowLink(Flexhook* row, const char* text, std::function<bool()> held) :
				Texthook(row->GetContent(), 0, 0, text), row(row), held(held) {
			SetColor(Tokens::Text::Action);
			SetHoverColor(Tokens::Text::ActionHover);
		}

		void OnDraw() {
			if (row->IsHovered() || IsPressed() || IsFocusMarked() || held())
				Texthook::OnDraw();
		}
};

ConditionForm::ConditionForm(HookGroup* tab, FormPage* page, Use use, Checker checker) :
		tab(tab), page(page), use(use), checker(checker), lastTag(0), emptyRow(NULL),
		generation(1), reveal(0), asTextRow(NULL), asTextLabel(NULL), asTextBox(NULL),
		problemRow(NULL), problemLabel(NULL), problemText(NULL), jointWidth(0), labelWidth(0),
		choiceWidth(0), statWidth(0), minWidth(0), wanted(NoRequest), wantedOf(0),
		wantedKind(ConditionBuilder::Written), menu(NULL), menuOf(0), entries(NULL), picker(NULL),
		pickerOpen(false), pickerWidth(0), pickClicked(-1), target(NoTarget), targetLine(NULL),
		targetBox(NULL) {
	typedef Flexhook::Rule Rule;
	const std::vector<ConditionStats::Kind>& stats = ConditionStats::Kinds();
	for (unsigned int kind = 0; kind < stats.size(); kind++)
		if (use == Matching || stats[kind].carried)
			offered.push_back(kind);
	statWidth = ComboWidth({ StatMeasured });
	if (use == Having) {
		labelWidth = TextWidth(StatsLabel) + MAP_ICON_LABEL_GAP;
		minWidth = statWidth + CF_GAP + NumberWidth(CF_VALUE_SHOWN, NoValue) + CF_GAP +
			Tokens::Size::Control;
	} else {
		MeasureCondition();
	}

	emptyRow = page->MakeRow();
	Texthook* said = emptyRow->Add(Shown(FieldLabel(emptyRow->GetContent(), EmptySaid)));
	said->SetColor(Tokens::Text::Muted);

	asTextRow = page->MakeRow();
	asTextLabel = asTextRow->Add(Shown(FieldLabel(asTextRow->GetContent(), AsTextLabel)));
	asTextBox = asTextRow->Add(Shown(Box(asTextRow->GetContent(), CF_INPUT_MIN, EmptyText)),
		Rule::Grow());
	problemRow = page->MakeRow();
	problemLabel = problemRow->Add(Shown(FieldLabel(problemRow->GetContent(), "")));
	problemText = problemRow->Add(Shown(FieldLabel(problemRow->GetContent(), "")));
	problemText->SetColor(Tokens::Text::Danger);

	menu = new Menuhook(tab->GetVisibility());
	tree = ConditionBuilder::NewList(Node::All);
	GiveRows(tree);
	loaded = ReadAll();
}

// The columns and the widest rows of a condition.
void ConditionForm::MeasureCondition() {
	for (int kind = 0; kind < ConditionBuilder::KindCount; kind++) {
		labelWidth = (std::max)(labelWidth, (unsigned int)Texthook::GetTextSize(
			ConditionBuilder::KindLabel((Kind)kind), Tokens::Type::Body).x + MAP_ICON_LABEL_GAP);
		if (ConditionBuilder::ShapeOf((Kind)kind) == ConditionBuilder::OneOf)
			choiceWidth = (std::max)(choiceWidth, ComboWidth(ConditionBuilder::Options((Kind)kind)));
	}
	jointWidth = CF_BOX_SIDE + (std::max)(TextWidth(Joint(true)), TextWidth(Joint(false))) + CF_GAP;
	// Of the rows that give up none of their width, the widest are a stat's and
	// the one with a tick box for each grade, whose controls stay in their
	// column in a box in a box.
	const unsigned int stat = statWidth + CF_GAP + ComboWidth(Labels(OpLabels, 3)) + CF_GAP +
		NumberWidth(CF_VALUE_SHOWN, AnyValue);
	unsigned int grades = labelWidth + 2 * CF_CHECK_GAP + CF_BOX_INSET;
	for (const char* grade : GradeLabels)
		grades += CHECK_BOX_SIZE + CHECK_LABEL_GAP + TextWidth(grade);
	minWidth = jointWidth + (std::max)(stat, grades) + CF_GAP + SplitWidth() + CF_GAP +
		Tokens::Size::Control + CF_BOX_SIDE;
}

void ConditionForm::BuildPicker() {
	picker = new Listhook(tab, 0, 0, 0, 0);
	picker->SetOnRowClicked([this](int row) { pickClicked = row; });
	picker->SetRowPadding(CF_PICKER_PADDING);
	// It hangs over the rest of the editor, so it brings its own panel, and is
	// offered a press ahead of what it covers.
	picker->SetFloating(true);
	picker->SetZOrder(-1);
	picker->SetActive(false);
}

const ConditionStats::Names& ConditionForm::GameNames() {
	static const ConditionStats::Names names = { SkillName, GameStats::Label, GameStats::Scale };
	return names;
}

// What the game calls a skill, or nothing where it has none.
std::string ConditionForm::SkillName(int skill) {
	// The table answers with what it was asked where it has no such skill.
	std::string asked = std::to_string(skill);
	std::string name = StatDescriptions::GetSkillName(asked);
	return name == asked ? std::string() : name;
}

// ---------------------------------------------------------------------------
// Rows

ConditionForm::Line* ConditionForm::LineOf(unsigned int tag) const {
	for (Line* line : lines)
		if (line->tag == tag)
			return line;
	return NULL;
}

void ConditionForm::Ask(Request request, unsigned int tag) {
	wanted = request;
	wantedOf = tag;
}

ConditionForm::Line* ConditionForm::NewLine(bool list) {
	Line* line = new Line();
	line->tag = ++lastTag;
	line->list = list;
	line->kind = ConditionBuilder::Written;
	line->row = page->MakeRow();
	// Built ahead of the row's controls, which are drawn over it.
	line->boxed = new Boxes(line->row);
	line->label = NULL;
	line->joint = NULL;
	line->joins = 0;
	line->joinsAll = true;
	line->splitLink = NULL;
	line->addLink = line->dropLink = NULL;
	line->wordsBox = NULL;
	line->wordsShown = "\n";
	line->choiceIndex = 0;
	for (bool& each : line->grade)
		each = false;
	line->minBox = line->maxBox = NULL;
	line->minStep = line->maxStep = NULL;
	line->minIndex = line->maxIndex = line->seenMin = line->seenMax = 0;
	line->tab = line->classes = NULL;
	line->skillBox = line->statBox = line->sumBox = line->rawBox = line->value = NULL;
	line->statIndex = line->tabIndex = line->classIndex = 0;
	line->opIndex = use == Having ? Exactly : AtLeast;
	line->skill = 0;
	line->stat = -1;
	line->scale = 1;
	line->sumShown = "\n";
	line->paramShown = NoParamShown;
	line->textBox = NULL;
	lines.push_back(line);
	return line;
}

// The foot of a list, where what is added to it lands. The list at the top
// cannot be taken out.
ConditionForm::Line* ConditionForm::MakeFoot() {
	Line* line = NewLine(true);
	const unsigned int tag = line->tag;
	HookGroup* on = line->row->GetContent();
	if (use == Having) {
		line->label = line->row->Add(Shown(FieldLabel(on, StatsLabel)));
		line->addLink = line->row->Add(Shown(Link(on, StatLabel, [this, tag]() {
			wantedKind = ConditionBuilder::Stat;
			Ask(AddKind, tag);
		})));
		return line;
	}
	line->addLink = line->row->Add(Shown(Link(on, FirstLabel, [this, tag]() { Ask(OpenAdd, tag); })));
	line->row->AddSpace(CF_GAP, 1);
	line->dropLink = line->row->Add(Link(on, "Remove group", [this, tag]() { Ask(Remove, tag); }));
	return line;
}

ConditionForm::Line* ConditionForm::MakeTerm(Kind kind) {
	typedef Flexhook::Rule Rule;
	Line* line = NewLine(false);
	const unsigned int tag = line->tag;
	line->kind = kind;
	Flexhook* row = line->row;
	HookGroup* on = row->GetContent();
	// A click on the word turns its list, which is a way to ask for alternatives.
	if (use == Matching) {
		line->joint = row->Add(Link(on, Joint(true), [this, tag]() { Ask(Flip, tag); }));
		row->AddSpace(CF_GAP);
	}
	// A stat's name is what says what its row is of.
	if (use == Having)
		line->label = row->Add(Shown(FieldLabel(on, StatsLabel)));
	else if (ConditionBuilder::ShapeOf(kind) != ConditionBuilder::Number)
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
		for (unsigned int each : offered)
			kinds.push_back(ConditionStats::Kinds()[each].label);
		if (use == Matching)
			kinds.push_back(SumLabel);
		kinds.push_back(AsWrittenLabel);
		for (const ConditionStats::Choice& choice : ConditionStats::Tabs())
			tabs.push_back(choice.label);
		for (const ConditionStats::Choice& choice : ConditionStats::Classes())
			classes.push_back(choice.label);

		// The stat, which of them for a stat there are several of, and how much
		// of it. A stat there is one of has room for all of it on one line, and
		// the rest go on to another in a narrow page. Whichever of the middle
		// ones the stat picked asks for is shown, the rest being put away.
		Flexhook* stat = row->Add(new Flexhook(on, Flexhook::Row),
			Rule::Grow().Aligned(Flex::AlignStart));
		stat->SetWrap(true, MAP_ICON_ROW_HEIGHT);
		stat->SetGap(CF_GAP);
		stat->SetTextLine(MAP_ICON_ROW_TEXT_TOP);
		HookGroup* in = stat->GetContent();
		// It gives up what a box in a box takes, so the number stays on the line
		// there too.
		stat->Add(Shown(Combo(in, statWidth, &line->statIndex, kinds)),
			Rule::Grow(1, (int)statWidth - 2 * CF_BOX_INSET).AtMost((int)ComboWidth(kinds)));
		line->tab = stat->Add(Combo(in, ComboWidth(tabs), &line->tabIndex, tabs), Rule::Kept());
		line->classes = stat->Add(Combo(in, ComboWidth(classes), &line->classIndex, classes),
			Rule::Kept());
		line->skillBox = box(stat, CF_INPUT_MIN, "Which skill", Rule::Grow(1, CF_INPUT_MIN));
		line->skillBox->SetClearOnFocus(true);
		line->statBox = box(stat, CF_INPUT_MIN, "Which stat", Rule::Grow(1, CF_INPUT_MIN));
		line->statBox->SetClearOnFocus(true);
		line->sumBox = box(stat, CF_INPUT_MIN, "Which stats", Rule::Grow(1, CF_INPUT_MIN));
		line->sumBox->SetClearOnFocus(true);
		line->rawBox = box(stat, CF_INPUT_MIN, "As BH.cfg names it", Rule::Grow(1, CF_INPUT_MIN));
		if (use == Matching)
			stat->Add(Shown(Combo(in, ComboWidth(Labels(OpLabels, 3)), &line->opIndex,
				Labels(OpLabels, 3))), Rule::Kept());
		const char* const unsaid = use == Matching ? AnyValue : NoValue;
		line->value = box(stat, NumberWidth(CF_VALUE_SHOWN, unsaid), unsaid, Rule::Kept());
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
	if (use == Matching) {
		line->splitLink = row->Add(new RowLink(row, SplitLabel(true),
			[this, tag]() { return menu->IsOpen() && menuOf == tag; }),
			Rule::Fixed((int)SplitWidth()));
		line->splitLink->SetOnClick([this, tag]() { Ask(OpenSplit, tag); });
		row->AddSpace(CF_GAP);
	}
	Buttonhook* remove = row->Add(new Buttonhook(on, 0, 0, Tokens::Size::Control, Icons::Close));
	remove->SetVariant(Buttonhook::Tertiary);
	remove->SetOnClick([this, tag]() { Ask(Remove, tag); });
	return line;
}

void ConditionForm::Free(Line* line) {
	if (targetLine == line)
		ClosePicker();
	lines.erase(std::remove(lines.begin(), lines.end(), line), lines.end());
	page->Destroy(line->row);
	delete line;
}

// A row for each node that has none yet, filled from what the node asks.
void ConditionForm::GiveRows(Node& node) {
	if (node.tag == 0) {
		Line* line = node.type == Node::Term ? MakeTerm(node.kind) : MakeFoot();
		if (node.type == Node::Term)
			LoadTerm(*line, node);
		node.tag = line->tag;
	}
	for (Node& child : node.children)
		GiveRows(child);
}

// The rows of nodes that have gone go too.
void ConditionForm::DropRows() {
	const std::vector<Line*> all = lines;
	for (Line* line : all) {
		Path at;
		if (!ConditionBuilder::Find(tree, line->tag, at))
			Free(line);
	}
}

// ---------------------------------------------------------------------------
// Stats

// The stat picked in a row, or NULL for several added together or one written out.
const ConditionStats::Kind* ConditionForm::KindOf(const Line& line) const {
	return line.statIndex < offered.size() ? &ConditionStats::Kinds()[offered[line.statIndex]] : NULL;
}

// Where a stat is in the dropdown. One that is not offered is written out.
unsigned int ConditionForm::IndexOf(unsigned int kind) const {
	const std::vector<unsigned int>::const_iterator at =
		std::find(offered.begin(), offered.end(), kind);
	return at == offered.end() ? WrittenIndex() : (unsigned int)(at - offered.begin());
}

bool ConditionForm::IsSum(const Line& line) const {
	return use == Matching && line.statIndex == offered.size();
}

unsigned int ConditionForm::WrittenIndex() const {
	return (unsigned int)offered.size() + (use == Matching ? 1 : 0);
}

// What the stat's row needs said besides the stat: a ConditionStats::Param, or
// one of the two that come after them.
unsigned int ConditionForm::ParamOf(const Line& line) const {
	const ConditionStats::Kind* kind = KindOf(line);
	return kind ? kind->param : IsSum(line) ? SumParam : WrittenParam;
}

void ConditionForm::ShowParam(Line& line) {
	unsigned int param = ParamOf(line);
	if (param == line.paramShown)
		return;
	line.paramShown = param;
	bool written = param != ConditionStats::NoParam && param != ConditionStats::TabParam &&
		param != ConditionStats::ClassParam && param != ConditionStats::SkillParam &&
		param != ConditionStats::StatParam && param != SumParam;
	line.tab->SetActive(param == ConditionStats::TabParam);
	line.classes->SetActive(param == ConditionStats::ClassParam);
	line.skillBox->SetActive(param == ConditionStats::SkillParam);
	line.statBox->SetActive(param == ConditionStats::StatParam);
	line.sumBox->SetActive(param == SumParam);
	line.rawBox->SetActive(written);
	generation++;
}

void ConditionForm::ClearStat(Line& line) {
	line.statIndex = line.tabIndex = line.classIndex = 0;
	line.skill = 0;
	line.stat = -1;
	line.scale = 1;
	line.sumWords.clear();
	line.sumShown = "\n";
	line.value->Clear();
	line.rawBox->Clear();
}

void ConditionForm::LoadStat(Line& line, const ConditionRows::StatRow& row) {
	ClearStat(line);

	const unsigned int asWritten = WrittenIndex();
	unsigned int kind = 0;
	int param = 0;
	int value = 0;
	ConditionStats::Shown(row.op, row.value, 1, value);
	if (ConditionStats::Split(row.what, kind, param) && IndexOf(kind) != asWritten) {
		line.statIndex = IndexOf(kind);
		switch (ConditionStats::Kinds()[kind].param) {
		case ConditionStats::TabParam: {
			const std::vector<ConditionStats::Choice>& tabs = ConditionStats::Tabs();
			for (unsigned int i = 0; i < tabs.size(); i++)
				if (tabs[i].number == param)
					line.tabIndex = i;
			// A tab with no name here is kept as it was written.
			if (tabs[line.tabIndex].number != param) {
				line.statIndex = asWritten;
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
				line.statIndex = asWritten;
				FillBox(line.rawBox, row.what);
			}
			break;
		}
		case ConditionStats::SkillParam:
			line.skill = param;
			break;
		case ConditionStats::StatParam:
			// A number that is part way between two that can be shown is kept as it
			// was written.
			if (ConditionStats::Shown(row.op, row.value, GameStats::Scale(param), value)) {
				line.stat = param;
				line.scale = GameStats::Scale(param);
			} else {
				line.statIndex = asWritten;
				FillBox(line.rawBox, row.what);
			}
			break;
		default:
			break;
		}
	} else if (use == Matching && ConditionStats::SplitSum(row.what, line.sumWords)) {
		line.statIndex = (unsigned int)offered.size();
	} else {
		line.statIndex = asWritten;
		FillBox(line.rawBox, row.what);
	}

	line.opIndex = row.op == '>' ? AtLeast : row.op == '=' ? Exactly : LessThan;
	WriteNumber(line.value, value, -1);
}

// False for a row that does not say enough yet to be asked: no number, or no
// stat picked or written out.
bool ConditionForm::ReadStat(Line& line, ConditionRows::StatRow& row) {
	int value = ReadNumber(line.value, CF_VALUE_DIGITS, -1);
	if (value < 0)
		return false;

	const ConditionStats::Kind* kind = KindOf(line);
	std::string what;
	int scale = 1;
	if (IsSum(line)) {
		// One stat is not a sum.
		if (line.sumWords.size() < 2)
			return false;
		for (const std::string& word : line.sumWords)
			what += (what.empty() ? "" : "+") + word;
	} else if (!kind) {
		what = Trim(line.rawBox->GetText());
		ConditionRows::StatRow asked;
		if (!ConditionRows::IsComparison(what + "=0", asked))
			return false;
	} else {
		int param = 0;
		switch (kind->param) {
		case ConditionStats::TabParam:
			param = ConditionStats::Tabs()[line.tabIndex].number;
			break;
		case ConditionStats::ClassParam:
			param = ConditionStats::Classes()[line.classIndex].number;
			break;
		case ConditionStats::SkillParam:
			param = line.skill;
			break;
		case ConditionStats::StatParam:
			if (line.stat < 0)
				return false;
			param = line.stat;
			scale = line.scale;
			break;
		default:
			break;
		}
		what = ConditionStats::Join(offered[line.statIndex], param);
	}

	row.what = what;
	row.orPrevious = false;
	row.op = line.opIndex == AtLeast ? '>' : line.opIndex == Exactly ? '=' : '<';
	row.value = ConditionStats::Held(row.op, value, scale);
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

Node ConditionForm::ReadTerm(Line& line) {
	Node term = ConditionBuilder::NewTerm(line.kind);
	term.tag = line.tag;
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

void ConditionForm::ReadTerms(Node& node) {
	if (node.type == Node::Term) {
		if (Line* line = LineOf(node.tag))
			node = ReadTerm(*line);
		return;
	}
	for (Node& child : node.children)
		ReadTerms(child);
}

Node ConditionForm::ReadAll() {
	Node now = tree;
	ReadTerms(now);
	return now;
}

// The rows a condition is shown as, in place of those there are.
void ConditionForm::LoadRows(const std::string& condition) {
	CloseRows();
	wanted = NoRequest;
	reveal = 0;
	tree = ConditionBuilder::Read(condition);
	DropRows();
	GiveRows(tree);
	loaded = ReadAll();
	generation++;
}

void ConditionForm::Load(const std::string& condition) {
	LoadRows(condition);
	FillBox(asTextBox, condition);
	FindProblem(condition);
}

bool ConditionForm::Collect(std::string& condition) {
	bool asked = false;
	if (asTextBox->IsFocused()) {
		const std::string typed = Trim(asTextBox->GetText());
		if (typed == condition)
			return false;
		condition = typed;
		LoadRows(condition);
		page->Reveal(asTextRow);
		asked = true;
	} else {
		Node now = ReadAll();
		if (now != loaded) {
			loaded = now;
			condition = ConditionBuilder::Write(now);
			asked = true;
		}
		ShowText(asTextBox, condition);
	}
	if (asked)
		FindProblem(condition);
	return asked;
}

void ConditionForm::FindProblem(const std::string& condition) {
	std::string found = checker ? checker(condition) : std::string();
	if (found.empty())
		found = ItemNames::Backwards(ConditionRows::Read(condition));
	if (found == problem)
		return;
	problem = found;
	problemText->SetText("%s", problem.c_str());
	generation++;
}

// Shuts what is open over the rows and takes the caret out of their boxes.
void ConditionForm::CloseRows() {
	if (picker)
		ClosePicker();
	menu->Close();
	for (Line* line : lines)
		for (Inputhook* box : line->boxes)
			box->SetFocused(false);
}

void ConditionForm::Close() {
	CloseRows();
	asTextBox->SetFocused(false);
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
				[line](const std::string& names) { return line->wordsBox->Fits(names); });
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
		// So does a stat's, and it is empty until one is picked.
		if (!(open && target == StatTarget)) {
			std::string name = line->stat < 0 ? std::string() : GameStats::Label(line->stat);
			ShowText(line->statBox, line->stat >= 0 && name.empty() ?
				"Stat " + std::to_string(line->stat) : name);
		}
		// And a sum's box the stats it adds.
		if (!(open && target == SumTarget)) {
			std::string sum = SumSaid(line->sumWords, line->sumBox);
			if (sum != line->sumShown) {
				line->sumShown = sum;
				FillBox(line->sumBox, sum);
			}
		}
	}
}

// Whose stat a row of one picked by name asks about.
GameStats::Holder ConditionForm::HolderOf(const Line& line) const {
	const ConditionStats::Kind* kind = KindOf(line);
	return kind && std::string(kind->word) == "CHARSTAT" ? GameStats::OfCharacter : GameStats::OfItem;
}

void ConditionForm::OpenPicker(Target which, Line* line, Inputhook* opened) {
	pickerOpen = true;
	target = which;
	targetLine = line;
	targetBox = opened;
	// A stat has its number after its name, for whoever has that from a guide.
	std::vector<ListColumn> columns;
	columns.push_back(ListColumn("", CHECK_BOX_SIZE + CHECK_LABEL_GAP, 0, 0, Tokens::Text::Body));
	columns.push_back(ListColumn("", 0, 1, 0, Tokens::Text::Action, Tokens::Text::Selected));
	if (target == StatTarget)
		columns.push_back(ListColumn("", TextWidth(CF_PICKER_NUMBER), 0, CF_GAP, Tokens::Text::Muted));
	picker->SetRows(std::vector<ListRow>());
	picker->SetColumns(columns);
	// Stats are often told apart by how their names end, so the list has room for
	// the longest whatever is typed.
	pickerWidth = 0;
	if (target == StatTarget) {
		unsigned int widest = 0;
		for (const LabelTokens::StatEntry* stat : GameStats::Matching(std::string(), HolderOf(*line)))
			widest = (std::max)(widest, TextWidth(stat->label.c_str()));
		pickerWidth = picker->GetWidthFor(columns[0].minWidth + widest + CF_GAP + columns[2].minWidth);
	}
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
	pickerNumbers.clear();

	auto heading = [&](const char* text) {
		listed.push_back(ListRow({ text }, true));
		pickerWords.push_back(std::string());
		pickerNumbers.push_back(-1);
	};
	auto add = [&](const std::string& word, int number, const std::string& name, bool ticked) {
		ListRow row({ "", name, number < 0 ? std::string() : std::to_string(number) });
		row.check = ticked ? 1 : 0;
		listed.push_back(row);
		pickerWords.push_back(word);
		pickerNumbers.push_back(number);
	};

	if (target == SkillTarget) {
		EnsureSkills();
		for (const Skill& skill : skills)
			if (needle.empty() || skill.search.find(needle) != std::string::npos)
				add(std::string(), skill.number, skill.name, skill.number == targetLine->skill);
	} else if (target == StatTarget) {
		for (const LabelTokens::StatEntry* stat :
				GameStats::Matching(Trim(pickerText), HolderOf(*targetLine)))
			add(std::string(), stat->number, stat->label, stat->number == targetLine->stat);
	} else if (target == SumTarget) {
		// Few enough to list whole, each where it always is.
		std::vector<std::string>& words = WordsOf(target);
		for (const std::string& word : ConditionStats::SumWords()) {
			std::string name = ConditionStats::Label(word, ConditionStats::Names());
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
		bool reading = target == SkillTarget ? skills.empty() :
			target == StatTarget ? GameStats::All().empty() : (!entries || entries->empty());
		ListRow none({ "", reading ? "Reading the game's tables" : "Nothing by that name" });
		none.colors = { Tokens::Text::Muted, Tokens::Text::Muted };
		listed.push_back(none);
		pickerWords.push_back(std::string());
		pickerNumbers.push_back(-1);
	}
	// A click not yet acted on was on a row that is no longer there.
	pickClicked = -1;
	picker->SetRows(listed);
	picker->SetScrollTop(0);
}

// An item is ticked or unticked, and any number of them can be. A skill or a stat
// is the one its row asks about, so picking it is the end of picking.
void ConditionForm::TakePick(int row) {
	if (row < 0 || row >= (int)pickerWords.size())
		return;
	if (target == SkillTarget) {
		if (pickerNumbers[row] < 0)
			return;
		targetLine->skill = pickerNumbers[row];
		ClosePicker();
		return;
	}
	if (target == StatTarget) {
		if (pickerNumbers[row] < 0)
			return;
		targetLine->stat = pickerNumbers[row];
		targetLine->scale = GameStats::Scale(targetLine->stat);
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
		} else if (typedIn(line->statBox)) {
			wanted = StatTarget;
			wantedBox = line->statBox;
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
	// Wider than its box where its names need it, and brought back from the tab's
	// edge where that would take it past.
	unsigned int width = (std::max)(targetBox->GetXSize(),
		(std::min)(pickerWidth, tab->GetXSize()));
	picker->SetBaseX((std::min)(boxX, tab->GetXSize() - (std::min)(width, tab->GetXSize())));
	if (screenBelow + height + CF_PICKER_DROP > Hook::GetScreenHeight() &&
			boxY >= height + CF_PICKER_DROP)
		picker->SetBaseY(boxY - CF_PICKER_DROP - height);
	else
		picker->SetBaseY(boxY + targetBox->GetYSize() + CF_PICKER_DROP);
	picker->SetSize(width, height);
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

// The kinds there are to add, by what opens the menu: the link at the foot of a
// list, or the one at the end of a term's row.
void ConditionForm::OpenMenu(Line& line, bool split) {
	Path at;
	if (!ConditionBuilder::Find(tree, line.tag, at))
		return;
	const Node& node = *ConditionBuilder::At(tree, at);
	std::vector<MenuItem> choices;
	menuKinds.clear();
	for (Kind kind : MenuKinds) {
		choices.push_back(MenuItem(ConditionBuilder::KindLabel(kind)));
		menuKinds.push_back(kind);
	}
	if (!split)
		choices.push_back(MenuItem(PairLabel(node.type == Node::All)).Divided());

	const unsigned int tag = line.tag;
	menuOf = tag;
	Hook* opener = split ? (Hook*)line.splitLink : line.addLink;
	menu->OpenBy(opener, CF_MENU_DROP, choices, [this, tag, split](unsigned int choice) {
		if (choice >= menuKinds.size()) {
			Ask(AddPair, tag);
			return;
		}
		wantedKind = menuKinds[choice];
		Ask(split ? SplitKind : AddKind, tag);
	});
}

// A row asked about may have gone since: the condition is loaded again whenever
// something else changes it.
void ConditionForm::DoRequest() {
	const Request request = wanted;
	wanted = NoRequest;
	Line* line = LineOf(wantedOf);
	Path at;
	if (request == NoRequest || !line || !ConditionBuilder::Find(tree, line->tag, at))
		return;

	// The list something was added to.
	Path into = at;
	bool added = true;
	switch (request) {
	case OpenAdd:
	case OpenSplit:
		OpenMenu(*line, request == OpenSplit);
		return;
	case AddKind:
		ConditionBuilder::Add(tree, at, ConditionBuilder::NewTerm(wantedKind));
		break;
	case SplitKind:
		ConditionBuilder::Split(tree, at, ConditionBuilder::NewTerm(wantedKind));
		break;
	case AddPair: {
		// What is asked two at a time is most often stats.
		const bool all = ConditionBuilder::At(tree, at)->type == Node::All;
		Node pair = ConditionBuilder::NewList(all ? Node::Any : Node::All);
		pair.children.assign(2, ConditionBuilder::NewTerm(ConditionBuilder::Stat));
		into = ConditionBuilder::Add(tree, at, pair);
		break;
	}
	case Flip:
		if (!ConditionBuilder::Find(tree, line->joins, at))
			return;
		ConditionBuilder::Flip(tree, at);
		added = false;
		break;
	default:
		ConditionBuilder::Remove(tree, at);
		added = false;
		break;
	}

	DropRows();
	GiveRows(tree);
	// With the foot of the list in view, so is what was added over it.
	if (added)
		reveal = ConditionBuilder::At(tree, into)->tag;
	generation++;
}

// Every word of a list is turned by a click on one, so all of them are lit while
// the mouse is on it. What is asked along with the rest is the usual thing, and
// said quietly; an alternative is not.
void ConditionForm::ColorJoints() {
	unsigned int lit = 0;
	for (const Line* line : lines)
		if (line->joint && line->joint->IsHovered())
			lit = line->joins;
	for (Line* line : lines) {
		if (!line->joint)
			continue;
		TextColor wanted = lit != 0 && line->joins == lit ? Tokens::Text::ActionHover :
			(line->joinsAll ? Tokens::Text::Muted : Tokens::Text::Action);
		if (line->joint->GetColor() != wanted)
			line->joint->SetColor(wanted);
	}
}

void ConditionForm::Sync(const std::vector<ItemNames::Entry>& named) {
	entries = &named;
	DoRequest();
	ColorJoints();

	for (Line* line : lines) {
		if (line->list)
			continue;
		ConditionBuilder::Shape shape = ConditionBuilder::ShapeOf(line->kind);
		if (shape == ConditionBuilder::Steps)
			KeepInOrder(*line);
		if (shape == ConditionBuilder::Steps || shape == ConditionBuilder::Range) {
			Node term = ReadTerm(*line);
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

// Puts a row where its place in the condition has it: its word against its
// label, whichever the word is, and its label's column ending where every other
// row's does, however many boxes the row is in and for as long as the label fits.
// Of the stats an item has, the first row is labelled for them all.
void ConditionForm::PlaceLine(Line& line, const Place& place, unsigned int width, bool first) {
	const bool empty = tree.children.empty();
	const unsigned int inset = place.depth > 1 ? (place.depth - 1) * CF_BOX_INSET : 0;
	const unsigned int above = place.opens * CF_BOX_ROOM;
	const unsigned int below = place.foot && place.depth > 0 ? CF_BOX_ROOM : 0;
	const unsigned int start = inset + (empty ? 0 : jointWidth);
	unsigned int left = start;

	if (line.joint) {
		line.joint->SetActive(place.joined);
		left -= CF_GAP;
		if (place.joined) {
			const Node& joins = *ConditionBuilder::At(tree, place.joins);
			line.joins = joins.tag;
			line.joinsAll = joins.type == Node::All;
			line.joint->SetText("%s", Joint(line.joinsAll));
			left -= TextWidth(Joint(line.joinsAll));
		}
	}
	if (line.splitLink) {
		const Node& in = *ConditionBuilder::At(tree, Path(place.at.begin(), place.at.end() - 1));
		line.splitLink->SetText("%s", SplitLabel(in.type == Node::All));
	}
	if (line.label) {
		if (use == Having)
			line.label->SetText("%s", first ? StatsLabel : "");
		const unsigned int least = line.label->GetNaturalXSize() + CF_GAP;
		line.row->SetRule(line.label, Flexhook::Rule::Fixed(
			(int)(std::max)(width > start ? width - start : 0, least)));
	}
	if (line.list && use == Matching) {
		const bool all = ConditionBuilder::At(tree, place.at)->type == Node::All;
		line.addLink->SetText("%s", empty ? FirstLabel : AddLabel(all));
		line.dropLink->SetActive(place.depth > 0);
	}

	line.boxed->Set(place);
	line.row->SetPadding((int)left, (int)above, use == Matching ? (int)(inset + CF_BOX_SIDE) : 0,
		(int)below);
	page->Add(line.row, above + below);
}

void ConditionForm::AddRows(unsigned int width) {
	typedef Flexhook::Rule Rule;
	if (use == Matching && tree.children.empty())
		page->Add(emptyRow);
	bool first = true;
	for (const Place& place : ConditionBuilder::Lay(tree)) {
		if (Line* line = LineOf(ConditionBuilder::At(tree, place.at)->tag))
			PlaceLine(*line, place, width, first);
		first = false;
	}
	if (use == Matching) {
		asTextRow->SetRule(asTextLabel, Rule::Fixed((int)width));
		page->Add(asTextRow);
	}
	if (!problem.empty()) {
		problemRow->SetRule(problemLabel, Rule::Fixed((int)width));
		page->Add(problemRow);
	}
	// What adds to the rest of the condition is wanted next as often as what adds
	// to the same list.
	if (Line* line = LineOf(reveal)) {
		page->Reveal(LineOf(tree.tag)->row);
		page->Reveal(line->row);
	}
	reveal = 0;
}
