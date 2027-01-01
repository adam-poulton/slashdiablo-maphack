#include "ItemPanel.h"
#include "ForgeCodec.h"
#include "ForgeControls.h"
#include "ForgeFile.h"
#include "GroundLines.h"
#include "TokenCompletions.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include "../Item/DropSounds.h"
#include "../Item/GameStats.h"
#include "../Item/ItemDisplay.h"
#include "../Item/Item.h"
#include "../Item/ItemForgeLocks.h"
#include "../Item/ItemSample.h"
#include "../Item/TestItems.h"
#include "../Settings/SettingsRegistry.h"
#include "../../BH.h"
#include "../../FilterSource.h"
#include "../../MPQInit.h"
#include "../../StringUtil.h"
#include "../../Drawing/Atoms/Dividerhook.h"
#include "../../Drawing/Atoms/Texthook/Texthook.h"
#include "../../Drawing/Molecules/Checkhook/Checkhook.h"
#include "../../Drawing/Molecules/Choicehook.h"
#include "../../Drawing/Molecules/Combohook/Combohook.h"
#include "../../Drawing/Molecules/Buttonhook/Buttonhook.h"
#include "../../Drawing/Molecules/Inputhook/Inputhook.h"
#include "../../Drawing/Molecules/Noticehook.h"
#include "../../Drawing/Organisms/Listhook/Listhook.h"
#include "../../Drawing/Organisms/MapIconhook/MapIconhook.h"
#include "../../Drawing/Organisms/Popups.h"
#include "../../Drawing/Organisms/Tablehook/Tablehook.h"
#include "../../Drawing/Molecules/Tabhook/Tabhook.h"
#include "../../Drawing/Molecules/Togglehook/Togglehook.h"

using namespace Drawing;
using namespace ForgeControls;
using namespace ItemForge;

// The least the list is shown in: seven rows. With more it scrolls.
#define IP_LIST_MIN_HEIGHT	(7 * MM_ROW_HEIGHT)

#define IP_SECTION_GAP		Tokens::Space::M
#define IP_OWN_GAP			Tokens::Space::M
#define IP_INPUT_MIN		150

#define IP_PREVIEW_LABEL	"In game"
#define IP_HIDDEN_TEXT		"\377c5Hidden"

// The rows of its page an editor is least shown with, under its name.
#define IP_PAGE_ROWS		10

// A rule's row is numbered clear of every group's.
#define IP_RULE_ID_OFFSET	100000

#define IP_NEW_TIER_NAME	"New tier"
#define IP_NEW_GROUP_NAME	"New group"
#define IP_NEW_TEST_NAME	"New item"
#define IP_RULES_GROUP		"Rules"

// The rows of the simulator's list that are not the player's items, as they are
// numbered after RuleId(0).
#define IP_TEST_GROUPS		0
#define IP_TEST_PRESETS		100

#define IP_TEST_OWN			"Your items"
#define IP_TEST_OTHERS		"Presets"
#define IP_TEST_HINT		"Point at an item in your inventory, stash or a shop."
#define IP_TEST_NO_ITEM		"Choose an item to see its label and marker."
#define IP_TEST_UNKNOWN		"\377c5No item chosen"
#define IP_TEST_HIDDEN		"Hidden. It has no label with Alt held."

// How tall the ground one item lies on is: the most, and the least where that would
// leave its page fewer rows than these.
#define IP_GROUND_MOST		130
#define IP_GROUND_LEAST		84
#define IP_GROUND_ROWS		11

// The lines a pasted one is shown over before it scrolls.
// The import page: how many lines the box for pasting shows, the group lines
// under no heading go into, how long what is typed is left to settle before
// it is read, and the widest a dropdown on the page is made.
#define IP_IMPORT_LINES		5
#define IP_IMPORT_HINT		"Paste ItemDisplay lines from BH.cfg"
#define IP_IMPORT_GROUP		"Imported"
#define IP_IMPORT_SETTLE	250
#define IP_IMPORT_COMBO_MAX	300
#define IP_IMPORT_NEW_GROUP	"A new group"
#define IP_IMPORT_EMPTY		"Paste lines from BH.cfg, or the whole file, to see what each becomes."
#define IP_IMPORT_NO_LINES	"None of what is pasted is an ItemDisplay line."

// The least the table of lines is shown in, and the page under it of the one picked.
// A line of the table goes on for so many lines of text and no more, since a row that
// the table's least does not hold whole would be drawn past its end; the page has all
// of it. The rows over them are as many as the page can have, with two lines of what
// the import adds.
#define IP_IMPORT_SUMMARY	(Tokens::Space::XS + 2 * PARAGRAPH_LINE_HEIGHT + Tokens::Space::S)
#define IP_IMPORT_TABLE_MIN	84
#define IP_IMPORT_CELL_MOST	4
#define IP_IMPORT_PAGE_MIN	84
#define IP_IMPORT_ROW_PADDING	(MAP_ICON_ROW_HEIGHT - PARAGRAPH_LINE_HEIGHT)
#define IP_IMPORT_HEAD		(DIVIDER_WIDTH + Tokens::Space::S)
#define IP_IMPORT_ROWS		7

#define IP_PART_NAMELESS	"Without %NAME% in it, this leaves the item's name out."

#define IP_GROUP_SEARCH_HINT	"Search groups"
#define IP_GROUP_SEARCH_EMPTY	"No groups match"

#define IP_SEARCH_HINT		"Search rules"
#define IP_SEARCH_EMPTY		"No rules match"

#define IP_UNDER_OFF		"This rule is not used while its group is off."
#define IP_GROUP_OFF		"None of these rules are used while the group is off."

// How long the filter is left to settle before what a rule hides is worked out.
#define IP_LOSS_SETTLE		250

#define IP_RULE_LOCKED		"This rule is locked. Unlock it to change it."
#define IP_UNDER_LOCKED		"This rule is locked with its group. Unlock the group to change it."
#define IP_GROUP_LOCKED		"This group and the rules in it are locked. Unlock it to change them."
#define IP_GROUP_HOLDS		"This group can't be switched, moved or deleted while a rule in it is locked."

// The least a group's rules are shown in, and the lines what one matches goes on for.
#define IP_GROUP_TABLE_MIN	84
#define IP_GROUP_CELL_MOST	3
#define IP_GROUP_LOCK_WIDTH	7
#define IP_GROUP_EMPTY		"No rules yet. + Rule adds one here."
#define IP_GROUP_EMPTY_LOCKED	"No rules in this group."
#define IP_NAMELESS			"No name"
#define IP_DESCRIPTION_HINT	"Added to the item's properties"

#define IP_SOUNDS_OFF		"Silent while Drop sounds is off"
#define IP_SOUND_MISSING	"Not in the sounds folder"

namespace {
	// In the order of ItemPanel's views.
	const char* const ViewLabels[] = { "Rules", "Tiers", "Names", "Simulator" };

	// In the order of ItemPanel's SimulatorShow, and of its BoardAs.
	const char* const SimulatorLabels[] = { "All", "Picked", "Last hovered" };
	const char* const BoardLabels[] = { "List", "On the ground" };

	// In the order of MarkerListhook::Showing. A rule in a group that is off is not
	// enabled, whatever its own switch is set to.
	const char* const ShowingLabels[] = { "All", "Enabled", "Disabled" };

	const char* const TestLineLabels[] = { "Item", "Decided by", "Tier", "Name parts",
		"On ground", "On map" };

	// What a part of the filter with nothing in it says in the editor's place.
	const char* const EmptyHints[] = {
		"No rules yet. Add one, or import lines from BH.cfg.",
		"No tiers. A rule can still set its whole look itself.",
		"No name parts. An item is called what the game calls it.",
		"",
	};

	const char* const ImportSources[] = { "Paste", "Filter file" };

	// The lines said of one picked to be looked over, in the order of ItemPanel's
	// ImportLine.
	const char* const ImportLineLabels[] = { "As written", "Matches", "Becomes",
		"Description", "Problem", "Left out" };

	// What the table says where none of the lines read are of the sort listed, in
	// the order of ImportShow.
	const char* const ImportNoneShown[ImportShowCount] = {
		"Every line is commented out.",
		"No new lines.",
		"No line is already in the Forge.",
		"No line has an error.",
	};

	const char* const NotifyDefaultLabel = "Item's own colour";
	const char* const NotifyOffLabel = "Not announced";

	// The text colours a notification can be said in, by the game's number.
	const char* const NotifyColorLabels[] = {
		"White", "Red", "Green", "Blue", "Gold", "Gray", "Black", "Tan", "Orange",
		"Yellow", "Dark green", "Purple",
	};
	const int NotifyColorCount = sizeof(NotifyColorLabels) / sizeof(NotifyColorLabels[0]);

	const char* const DoesLabels[] = { "Shows", "Hides" };

	// What a name part does, in the order of ItemForge::NameChange.
	const char* const ChangeLabels[NameChangeCount] = {
		"Colours the name", "Goes before the name", "Goes after the name",
		"Goes around the name", "Replaces the name",
	};

	// The room a rule's items are given where it is said by what it asks.
	const size_t SaidItems = 28;

	// What a rule goes by in its row: its name, or where it has none what it
	// asks, which is said.
	std::string RuleLabel(const ItemForge::Rule& rule, const std::string& said) {
		std::string label = !rule.name.empty() ? rule.name : said;
		if (rule.hide)
			label += " - hidden";
		return label;
	}

	std::string GroupLabel(const ItemForge::Group& group) {
		return group.name.empty() ? std::string("Group") : group.name;
	}

	// What there is to say of a group's rules together, some number of which cannot
	// be read.
	std::string GroupSaid(const ItemForge::Group& group, unsigned int unread) {
		const size_t held = group.rules.size();
		if (held == 0)
			return std::string();
		size_t on = 0, locked = 0;
		for (const ItemForge::Rule& rule : group.rules) {
			on += rule.enabled ? 1 : 0;
			locked += rule.locked ? 1 : 0;
		}
		std::string said = std::to_string(held) + (held == 1 ? " rule, " : " rules, ") +
			std::to_string(on) + " switched on";
		if (locked > 0 && !group.locked)
			said += ", " + std::to_string(locked) + " locked";
		said += ".";
		if (unread > 0)
			said += " " + std::to_string(unread) + (unread == 1 ? " has" : " have") +
				" an error and" + (unread == 1 ? " matches" : " match") + " nothing.";
		if (held > 1)
			said += " The first rule an item matches decides about it.";
		return said;
	}

	// A label as it is on the ground, its lines one after another.
	std::string OnOneLine(const std::string& label) {
		std::string line;
		for (const std::string& each : GroundLines::Stack(label))
			line += (line.empty() ? "" : " ") + each;
		return line;
	}

	// What a name part goes by where it has no name: what it does.
	std::string PartLabel(const NamePart& part) {
		std::string label = part.name;
		if (label.empty()) {
			switch (part.change) {
			case Colour: label = "Colour " + part.text; break;
			case Prefix: label = "Before: " + part.text; break;
			case Suffix: label = "After: " + part.text; break;
			case Around: label = "Around: " + part.text; break;
			default: label = "Becomes " + part.text; break;
			}
		}
		return label;
	}

	ItemAttributes* LookUpItem(const std::string& code) {
		std::map<std::string, ItemAttributes*>::iterator found = ItemAttributeMap.find(code);
		return found == ItemAttributeMap.end() ? NULL : found->second;
	}

	// A row's number, for a tier, a name part or a group by its place, and for a
	// rule by its place among all the rules.
	int PlaceId(int index) { return 1000 + index; }
	int RuleId(int flat) { return 1000 + IP_RULE_ID_OFFSET + flat; }

	// And for a row of the simulator's that is not one of the player's items.
	int TestId(int row) { return RuleId(row); }

	// The row of an item that comes with the Forge, by its group and its place
	// there.
	int PresetId(unsigned int group, unsigned int index) {
		unsigned int flat = index;
		for (unsigned int g = 0; g < group; g++)
			flat += (unsigned int)TestItems::Presets()[g].items.size();
		return TestId(IP_TEST_PRESETS + (int)flat);
	}

	// What a test item is, in words.
	std::string TestSaid(const TestItem& test, const std::vector<ItemNames::Entry>& entries) {
		return ItemNames::Describe(entries, ConditionRows::Read(test.item), SaidItems,
			ConditionForm::GameNames());
	}

	std::string TestLabel(const TestItem& test, const std::vector<ItemNames::Entry>& entries) {
		if (!test.name.empty())
			return test.name;
		return test.item.empty() ? std::string(IP_NEW_TEST_NAME) : TestSaid(test, entries);
	}

	// What both filters make of a test item, under the levels set and in the kind
	// of game being played. Not judged where no item is named.
	ItemTrace Judged(const std::string& item) {
		ItemSample::Sample sample(ConditionRows::Read(item), LookUpItem);
		if (!sample.Known())
			return ItemTrace();
		return TraceSample(sample.Facts(), SampleContext(sample), sample.Values());
	}

	// Reads a condition the way the game will, to say what is wrong with it where
	// something is.
	std::string WhyUnreadable(const std::string& condition) {
		Filter one;
		ItemForge::Group holder;
		ItemForge::Rule asked;
		asked.condition = condition;
		holder.rules.push_back(asked);
		one.groups.push_back(holder);
		Compiled compiled(one, ItemDisplay::FilterSettings());
		return compiled.Problems().empty() ? std::string() : compiled.Problems()[0].message;
	}

	// An item as it lies on the ground, with no label where the filter hides it.
	GroundView::Item OnTheGround(int id, const ItemTrace& trace) {
		const ItemDescription::Base* base = ItemDescription::FindBase(trace.code);
		GroundView::Item item = { id, base ? base->groundImage : std::string(),
			trace.hidden ? std::string() : trace.label, trace.color };
		return item;
	}

	TestCard CardOf(int id, const std::string& name, const ItemTrace& trace) {
		TestCard card;
		card.id = id;
		card.name = name;
		card.look.label = !trace.judged ? std::string(IP_TEST_UNKNOWN) :
			trace.hidden ? std::string(IP_HIDDEN_TEXT) : trace.label;
		card.look.color = trace.color;
		card.look.marker = trace.marker;
		return card;
	}
}

ItemPanel::ItemPanel(UI* ui, std::string name, Shared* shared) :
		MarkerPanel(ui, name, Settings::Section::ForgeItems), shared(shared), seenRevision(0),
		modelStamp(1), built(false), view(RulesView), rowsView(ViewCount), rowsModel(0),
		rowsTests(0), rowsItems(0), rowsRevision(1), importing(false), importPicked(-1),
		editingKind(NoKind), editingIndex(-1), editingGroup(-1),
		itemEntriesFrom(0), editPage(NULL), form(NULL), testPage(NULL), testForm(NULL),
		testBoard(NULL),
		ownLabel(false), ownPing(false), ownNotify(false), ownTracking(false),
		ownSound(false), importSource(FromPaste), importEnabled(true), importFileIndex(0),
		importIntoIndex(0), importCommented(false), importReadSource(FromPaste),
		importReadStamp(0), importTypedTick(0), importCommentedTaken(false),
		importAnyCommented(false), importHeaded(false), importAddedTicks(0), importAddedInto(-1),
		importTicks(0), ruleSetsIcon(false), ruleLine(MapIconOverride::LineUnchanged),
		pingIndex(0), notifyIndex(0), tierIndex(0), doesIndex(0), changeIndex(Prefix),
		colorIndex(0), soundIndex(0), soundRevision(0), tracked(true), enabled(true),
		testGeneration(0), testFilterRevision(0), testsFrom(0), testsRevision(0), testShown(-1),
		testShownAs(ShowAllItems), testShownStamp(0),
		testShownRevision(0), previewStamp(0),
		wantAddTier(false), wantAddRule(false), wantAddGroup(false), wantAddPart(false),
		wantImport(false), wantAddTest(false), wantCopyTest(false), wantPlay(false),
		removeKind(NoKind), removeGroup(-1), removeIndex(-1), removeConfirmed(false),
		labelsStamp(0), labelsFrom(0), pingWidth(0), notifyWidth(0), tierWidth(0),
		changeWidth(0), colorWidth(0), soundWidth(0), ownWidth(0), lookWidth(0) {
	static_assert(ExtraIdBase == 1000, "the rows are numbered from where a panel's own start");
	for (int& each : picked)
		each = -1;
	model = shared->Get();
	seenRevision = shared->Revision();
}

// Built as the panel first draws, which is on the thread that can measure text.
void ItemPanel::BuildControls() {
	built = true;
	typedef Flexhook::Rule Rule;

	// The factories make a control put away, for an editor that lays each out
	// by hand. Here a control is always there, and its row is what comes and
	// goes.
	auto on = [](Hook* hook) { hook->SetActive(true); };
	auto label = [&](Flexhook* line, const char* text, TextColor color) {
		Texthook* made = line->Add(FieldLabel(line->GetContent(), text));
		made->SetColor(color);
		on(made);
		return made;
	};
	auto box = [&](Flexhook* line, const char* hint) {
		Inputhook* made = line->Add(Box(line->GetContent(), IP_INPUT_MIN, hint), Rule::Grow());
		on(made);
		return made;
	};
	auto combo = [&](Flexhook* line, unsigned int width, unsigned int* index,
			const std::vector<std::string>& options) {
		Combohook* made = line->Add(Combo(line->GetContent(), width, index, options), Rule::Kept());
		on(made);
		return made;
	};
	auto link = [&](Flexhook* line, const char* text, std::function<void()> clicked) {
		Texthook* made = line->Add(Link(line->GetContent(), text, clicked));
		on(made);
		return made;
	};

	// Over the list, which part of the filter it shows; under it, what adds to
	// that part.
	Flexhook* line = AddPlainRow(ListHead());
	viewTabs = line->Add(new Tabhook(line->GetContent(), 0, 0,
		std::vector<std::string>(ViewLabels, ViewLabels + ViewCount)), Rule::Grow());
	viewTabs->SetFill(true);
	viewTabs->SetOnPicked([this](unsigned int tab) { wantView = (int)tab; });

	searchRow = AddPlainRow(ListHead());
	searchBox = box(searchRow, IP_SEARCH_HINT);
	searchBox->SetSelectOnFocus(true);
	showingRow = AddPlainRow(ListHead());
	Segmentedhook* showingChoice = showingRow->Add(new Segmentedhook(showingRow->GetContent(), 0, 0,
		&showing, std::vector<std::string>(ShowingLabels, ShowingLabels + 3)), Rule::Grow());
	showingChoice->SetFill(true);
	simulatorRow = AddPlainRow(ListHead());
	Segmentedhook* simulatorChoice = simulatorRow->Add(new Segmentedhook(
		simulatorRow->GetContent(), 0, 0, &simulatorShow,
		std::vector<std::string>(SimulatorLabels, SimulatorLabels + 3)), Rule::Grow());
	simulatorChoice->SetFill(true);
	list->SetEmptyText(IP_SEARCH_EMPTY);
	list->SetHasMenus(true);

	// What is made here starts from the left; Import, which brings in what was
	// made in BH.cfg, stands apart at the far end.
	addRuleAction = AddListButton("+ Rule", [this]() { wantAddRule = true; });
	addGroupAction = AddListButton("+ Group", [this]() { wantAddGroup = true; });
	addTierAction = AddListButton("+ Tier", [this]() { wantAddTier = true; });
	addPartAction = AddListButton("+ Name part", [this]() { wantAddPart = true; });
	addTestAction = AddListButton("+ Item", [this]() { wantAddTest = true; });
	PushListButtonsApart();
	importAction = AddListButton("Import", [this]() { wantImport = true; });

	Flexhook* column = DetailColumn();

	emptyHint = column->Add(new Emptyhook(column->GetContent(), 0, 0, ""),
		Rule::Grow().Aligned(Flex::AlignStretch));

	// Lines brought in from BH.cfg: where they come from, what is done with
	// them, what that adds, and every line with what it becomes.
	importForm = column->Add(new Flexhook(column->GetContent(), Flexhook::Column), Rule::Grow());
	Flexhook* importFromRow = AddFormRow(importForm, "From");
	importSourceChoice = importFromRow->Add(new Segmentedhook(importFromRow->GetContent(), 0, 0,
		&importSource,
		std::vector<std::string>(ImportSources, ImportSources + 2)));
	importLinesRow = AddTallRow(importForm, "Lines");
	importBox = box(importLinesRow, IP_IMPORT_HINT);
	importBox->SetWraps(IP_IMPORT_LINES, IP_IMPORT_LINES);
	importBox->SetKeepsLines(true);
	importBox->SetOnSubmit([this]() { importSubmitted = true; });
	importFileRow = AddFormRow(importForm, "File");
	importFileBox = combo(importFileRow, IP_INPUT_MIN, &importFileIndex,
		std::vector<std::string>(1, FilterSource::Default));
	importPairRow = AddPairRow(importForm);
	importIntoField = AddField(importPairRow, "Into");
	importIntoBox = combo(importIntoField, IP_INPUT_MIN, &importIntoIndex,
		std::vector<std::string>(1, IP_IMPORT_NEW_GROUP));
	Flexhook* importOnField = AddField(importPairRow, "Switched on");
	importToggle = importOnField->Add(new Togglehook(importOnField->GetContent(), 0, 0, &importEnabled));
	importFields.Add(importPairRow, importIntoField);
	importFields.Add(importPairRow, importOnField);
	importCommentedRow = AddFormRow(importForm, "");
	importCommentedCheck = importCommentedRow->Add(Check(importCommentedRow->GetContent(),
		&importCommented, "Include lines commented out"));
	on(importCommentedCheck);
	// Two lines tall whether or not what is said takes both, so that the table stays
	// where it is under a box being ticked.
	Rule summaryRule;
	summaryRule.least = IP_IMPORT_SUMMARY;
	Flexhook* summaryRow = importForm->Add(new Flexhook(importForm->GetContent(), Flexhook::Column),
		summaryRule);
	summaryRow->SetAlign(Flex::AlignStretch);
	importSummary = summaryRow->Add(new Paragraphhook(summaryRow->GetContent(), 0, 0, "",
		Tokens::Text::Muted));
	importShowRow = AddFormRow(importForm, "Show");
	importShowChoice = importShowRow->Add(new Segmentedhook(importShowRow->GetContent(), 0, 0,
		&importShow, ImportShowLabels(std::vector<ImportEntry>(), false)));
	importForm->AddSpace(Tokens::Space::XS);
	importTable = importForm->Add(new Tablehook(importForm->GetContent(), 0, 0, 0, 0),
		Rule::Grow(1, IP_IMPORT_TABLE_MIN).Aligned(Flex::AlignStretch));
	importTable->SetColumns({
		TableColumn("", CHECK_BOX_SIZE).Aligned(Center),
		TableColumn("Line", 0, 0, Tokens::Text::Muted).Aligned(Right),
		TableColumn("Name", 80, 2),
		TableColumn("Condition", 120, 3, Tokens::Text::Value).Wrapping(IP_IMPORT_CELL_MOST),
		TableColumn("Becomes", 90, 2, Tokens::Text::Value).Wrapping(IP_IMPORT_CELL_MOST),
	});
	importTable->SetSelects(true);
	importTable->SetOnTicked([this](int row) { importTicked = row; });

	importDetail = importForm->Add(new Flexhook(importForm->GetContent(), Flexhook::Column));
	importDetail->SetAlign(Flex::AlignStretch);
	importDetail->AddDivider();
	importDetail->AddSpace(Tokens::Space::S);
	importDetailRegion = importDetail->Add(
		new Flexhook(importDetail->GetContent(), Flexhook::Column), Rule::Grow());
	importPage = new Scrollhook(tab, 0, 0, 0, 0);
	importPage->SetActive(false);
	HookGroup* said = importPage->GetContent();
	for (int i = 0; i < ImportLineCount; i++) {
		importLabels[i] = FieldLabel(said, ImportLineLabels[i]);
		importValues[i].text = new Paragraphhook(said, 0, 0, "",
			i == ImportWrong ? Tokens::Text::Danger : Tokens::Text::Body);
	}
	importTileLabel = FieldLabel(said, IP_PREVIEW_LABEL);
	importTile = new LookTile(said);

	// What edits the one picked. Its name and whether it is used stay where
	// they are, over the page, which scrolls in the room the column has left.
	editForm = column->Add(new Flexhook(column->GetContent(), Flexhook::Column), Rule::Grow());
	nameRow = AddFormRow(editForm, "Name");
	nameBox = box(nameRow, "");
	nameBox->SetSelectOnFocus(true);
	// The switch and the gap before it are one child, so a page without the
	// switch has its name box end where its rows do.
	enabledSlot = nameRow->Add(new Flexhook(nameRow->GetContent(), Flexhook::Row),
		Rule().Aligned(Flex::AlignStretch));
	enabledSlot->SetPadding(IP_OWN_GAP, 0, 0, 0);
	enabledSlot->SetTextLine(MAP_ICON_ROW_TEXT_TOP);
	enabledToggle = enabledSlot->Add(new Togglehook(enabledSlot->GetContent(), 0, 0, &enabled));
	// As wide as either label needs, so that nothing moves as it changes.
	lockSlot = nameRow->Add(new Flexhook(nameRow->GetContent(), Flexhook::Row));
	lockSlot->SetPadding(IP_OWN_GAP, 0, 0, 0);
	lockSlot->SetTextLine(MAP_ICON_ROW_TEXT_TOP);
	lockSlot->SetJustify(Flex::JustifyEnd);
	lockAction = lockSlot->Add(new Buttonhook(lockSlot->GetContent(), 0, 0, Tokens::Size::Control,
		std::string("Unlock")));
	lockAction->SetOnClick([this]() { wantLock = true; });
	nameRow->SetRule(lockSlot, Rule::Fixed((int)(IP_OWN_GAP + lockAction->GetXSize()))
		.Aligned(Flex::AlignStretch));
	// Under the switch and the lock, which stay where they are as turning either
	// brings one of these and takes it away.
	auto banner = [&](Flexhook** row, Bannerhook::Tone tone) {
		*row = editForm->Add(new Flexhook(editForm->GetContent(), Flexhook::Column));
		(*row)->SetAlign(Flex::AlignStretch);
		return (*row)->Add(new Bannerhook((*row)->GetContent(), 0, 0, "", tone));
	};
	lockedBanner = banner(&lockedRow, Bannerhook::Info);
	offBanner = banner(&offRow, Bannerhook::Warning);
	lossBanner = banner(&lossRow, Bannerhook::Warning);
	boardHead = AddPlainRow(editForm);
	boardHead->SetWrap(true, MAP_ICON_ROW_HEIGHT);
	testLevels = boardHead->Add(FieldLabel(boardHead->GetContent(), ""));
	testLevels->SetColor(Tokens::Text::Muted);
	on(testLevels);
	boardHead->AddSpace(IP_OWN_GAP, 1);
	boardHead->Add(new Segmentedhook(boardHead->GetContent(), 0, 0, &boardAs,
		std::vector<std::string>(BoardLabels, BoardLabels + 2)));
	editForm->AddSpace(Tokens::Space::XS);
	pageRegion = editForm->Add(new Flexhook(editForm->GetContent(), Flexhook::Column), Rule::Grow());

	// A group asks nothing of an item, so in the page's place it has its rules.
	groupForm = editForm->Add(new Flexhook(editForm->GetContent(), Flexhook::Column), Rule::Grow());
	groupForm->SetAlign(Flex::AlignStretch);
	groupSaidRow = groupForm->Add(new Flexhook(groupForm->GetContent(), Flexhook::Column));
	groupSaidRow->SetAlign(Flex::AlignStretch);
	groupSaid = groupSaidRow->Add(new Paragraphhook(groupSaidRow->GetContent(), 0, 0, "",
		Tokens::Text::Muted));
	groupTable = groupForm->Add(new Tablehook(groupForm->GetContent(), 0, 0, 0, 0),
		Rule::Grow(1, IP_GROUP_TABLE_MIN));
	groupTable->SetOnTicked([this](int row) { groupTicked = row; });
	groupTable->SetOnRowClicked([this](int row) { groupClicked = row; });
	SetGroupColumns(true);
	groupMinWidth = groupTable->GetMinXSize();

	// The rows of the page. One starts with its label, in the column every
	// label shares. One that holds two fields lays them side by side where both
	// fit, and one under the other where they do not.
	// What is over and under the page ends where the page's rows do, short of
	// its scrollbar.
	editPage = new FormPage(tab);
	nameRow->SetPadding(0, 0, (int)editPage->Gutter(), 0);
	summaryRow->SetPadding(0, Tokens::Space::XS, (int)editPage->Gutter(), Tokens::Space::S);
	for (Flexhook* row : { importFromRow, importLinesRow, importFileRow, importPairRow,
			importCommentedRow, importShowRow })
		row->SetPadding(0, 0, (int)editPage->Gutter(), 0);
	for (Flexhook* row : { lockedRow, offRow })
		row->SetPadding(0, Tokens::Space::XS, (int)editPage->Gutter(), Tokens::Space::XS);
	groupSaidRow->SetPadding(0, Tokens::Space::XS, (int)editPage->Gutter(), Tokens::Space::S);
	auto pageRow = [&](const char* text) {
		Flexhook* row = editPage->MakeRow();
		Texthook* name = row->Add(FieldLabel(row->GetContent(), text));
		on(name);
		pageLabels.push_back({ row, name });
		return row;
	};
	auto pairRow = [&]() {
		Flexhook* row = editPage->MakeRow();
		FieldPairs::MakePair(row, MAP_ICON_ROW_HEIGHT);
		return row;
	};
	auto field = [&](Flexhook* pair, const char* text) {
		Flexhook* made = pair->Add(new Flexhook(pair->GetContent(), Flexhook::Row),
			Rule::Grow().Aligned(Flex::AlignStart));
		made->SetTextLine(MAP_ICON_ROW_TEXT_TOP);
		Texthook* name = made->Add(FieldLabel(made->GetContent(), text));
		on(name);
		pageLabels.push_back({ made, name });
		fields.Add(pair, made);
		return made;
	};
	lookSection = editPage->MakeHeading("Look", &lookFold);
	nameSection = editPage->MakeHeading("Name", &nameFold);
	matchSection = editPage->MakeHeading("Matches", &matchFold);

	// Whether a rule shows its item or hides it, and for one that shows it the
	// tier its look starts from.
	doesRow = pairRow();
	line = field(doesRow, "Does");
	line->Add(new Segmentedhook(line->GetContent(), 0, 0, &doesIndex,
		std::vector<std::string>(DoesLabels, DoesLabels + 2)));
	std::vector<std::string> none;
	none.push_back("None");
	tierField = field(doesRow, "Tier");
	tierWidth = IP_INPUT_MIN;
	tierBox = combo(tierField, tierWidth, &tierIndex, none);
	hiddenRow = pageRow("");
	label(hiddenRow, "A hidden item has no look to set.", Tokens::Text::Muted);

	// How something looks. A rule in a tier starts each field with the tick
	// that makes the field its own.
	auto own = [&](Flexhook* row, bool* value) {
		Checkhook* tick = Check(row->GetContent(), value, "Own");
		on(tick);
		if (ownWidth == 0)
			ownWidth = tick->GetXSize() + IP_OWN_GAP;
		row->AddChild(tick, Rule::Fixed((int)ownWidth));
		return tick;
	};
	labelRow = pageRow("Label");
	ownLabelCheck = own(labelRow, &ownLabel);
	labelBox = TokenCompletions::OfferTokens(box(labelRow, "%NAME%"), LabelTokens::InLabel);

	std::vector<std::string> levels;
	for (unsigned int level = 0; level <= MaxPingLevel; level++)
		levels.push_back(std::to_string(level));
	pingWidth = ComboWidth(levels);
	pingNotifyRow = pairRow();
	line = field(pingNotifyRow, "Ping level");
	ownPingCheck = own(line, &ownPing);
	pingBox = combo(line, pingWidth, &pingIndex, levels);

	std::vector<std::string> notifies;
	notifies.push_back(NotifyDefaultLabel);
	notifies.push_back(NotifyOffLabel);
	for (const char* color : NotifyColorLabels)
		notifies.push_back(color);
	notifyWidth = ComboWidth(notifies);
	line = field(pingNotifyRow, "Announced");
	ownNotifyCheck = own(line, &ownNotify);
	notifyBox = combo(line, notifyWidth, &notifyIndex, notifies);
	FillNotifyOptions(NotifyDefault);

	std::vector<std::string> sounds;
	sounds.push_back(DropSounds::Label(0));
	for (const DropSounds::Named& named : DropSounds::Offered())
		if (named.number < DropSounds::FirstFile)
			sounds.push_back(named.label);
	soundWidth = ComboWidth(sounds);
	soundTrackerRow = pairRow();
	// Why the sound is not heard is part of its field, so it stays under the sound
	// where the tracker's field is under that.
	Flexhook* soundField = soundTrackerRow->Add(
		new Flexhook(soundTrackerRow->GetContent(), Flexhook::Column));
	soundField->SetAlign(Flex::AlignStretch);
	auto soundLine = [&](const char* text) {
		Flexhook* made = AddPlainRow(soundField);
		Texthook* name = made->Add(FieldLabel(made->GetContent(), text));
		on(name);
		pageLabels.push_back({ made, name });
		return made;
	};
	fields.Add(soundTrackerRow, soundField);
	line = soundLine("Sound");
	ownSoundCheck = own(line, &ownSound);
	soundBox = combo(line, soundWidth, &soundIndex, sounds);
	line->AddSpace(IP_OWN_GAP);
	playAction = link(line, "Play", [this]() { wantPlay = true; });
	silentRow = soundLine("");
	silentText = label(silentRow, "", Tokens::Text::Muted);
	FillSoundOptions(0);
	SizeLookChoices();

	line = field(soundTrackerRow, "Tracker");
	ownTrackingCheck = own(line, &ownTracking);
	trackedCheck = line->Add(Check(line->GetContent(), &tracked, "Counted as a drop"));
	on(trackedCheck);

	std::vector<MapIcon::Icon> icons;
	for (int icon = 0; icon < MapIcon::IconCount; icon++)
		if (icon != MapIcon::Chest)
			icons.push_back((MapIcon::Icon)icon);
	MapIconOptions options(icons, true, true);
	options.preview = false;
	HookGroup* looks = editPage->Content();
	tierEditor = new MapIconhook(looks, 0, 0, &tier.look.marker, options);
	ruleEditor = new MapIconhook(looks, 0, 0, &ruleStyle, options,
		MapIconOverride(&ruleSetsIcon, &ruleLine, &ruleBase));
	loneEditor = new MapIconhook(looks, 0, 0, &ruleStyle, options);
	for (MapIconhook* editor : { tierEditor, ruleEditor, loneEditor }) {
		editor->SetCompact(true);
		editPage->Keep(editor);
	}

	descriptionRow = pageRow("Description");
	descriptionBox = TokenCompletions::OfferTokens(
		box(descriptionRow, IP_DESCRIPTION_HINT), LabelTokens::InDescription);

	// What a name part does, with what, and what it adds to the description.
	std::vector<std::string> changes(ChangeLabels, ChangeLabels + NameChangeCount);
	changeWidth = ComboWidth(changes);
	partDoesRow = pageRow("Does");
	changeBox = combo(partDoesRow, changeWidth, &changeIndex, changes);
	partWithRow = pageRow("With");
	textBox = TokenCompletions::OfferTokens(box(partWithRow, ""), LabelTokens::InLabel);
	colorWidth = ComboWidth(ColorNames());
	colorBox = combo(partWithRow, colorWidth, &colorIndex, ColorNames());
	partNamelessRow = pageRow("");
	label(partNamelessRow, "", Tokens::Text::Danger)->SetText("%s", IP_PART_NAMELESS);
	partDescriptionRow = pageRow("Description");
	partDescriptionBox = TokenCompletions::OfferTokens(
		box(partDescriptionRow, IP_DESCRIPTION_HINT),
		LabelTokens::InDescription);

	// What it matches, which is the form's own rows.
	form = new ConditionForm(tab, editPage, ConditionForm::Matching, WhyUnreadable);

	// What the one in hand comes to in a game, at the foot of the column
	// however far the page is scrolled: in the column the page's fields start in,
	// its marker on the map and its label, and for an item of the simulator's the
	// ground it lies on.
	previewForm = editForm->Add(new Flexhook(editForm->GetContent(), Flexhook::Row));
	previewForm->SetPadding(0, IP_SECTION_GAP, (int)editPage->Gutter(), 0);
	previewLabel = previewForm->Add(FieldLabel(previewForm->GetContent(), IP_PREVIEW_LABEL));
	on(previewLabel);
	previewTile = previewForm->Add(new LookTile(previewForm->GetContent()), Rule::Grow());
	testGround = previewForm->Add(new GroundView(previewForm->GetContent()), Rule::Grow());

	// The simulator's page. Of many items it is a board of them, or the ground they
	// lie on in its place; of one it is what the item is, then what was decided
	// about it, a line for each thing there is to say.
	testPage = new FormPage(tab);
	boardHead->SetPadding(0, 0, (int)testPage->Gutter(), 0);
	testBoard = new TestBoard(testPage, [this](int id) { wantTest = id; });
	boardGround = new GroundView(tab);
	boardGround->SetOnPicked([this](int id) { wantTest = id; });
	boardGround->SetGutter(true);
	testForm = new ItemForm(tab, testPage, WhyUnreadable);
	auto testRow = [&](const char* text, Texthook** name) {
		Flexhook* row = testPage->MakeRow();
		*name = label(row, text, Tokens::Text::Label);
		testPageLabels.push_back({ row, *name });
		return row;
	};
	testItemSection = testPage->MakeHeading("What it is", &testItemFold);
	testVerdictSection = testPage->MakeHeading("What the filter does", &testVerdictFold);
	testHintRow = testPage->MakeRow();
	testHint = label(testHintRow, "", Tokens::Text::Muted);
	for (int i = 0; i < TestLineCount; i++) {
		testLines[i] = testRow(TestLineLabels[i], &testLabels[i]);
		testLines[i]->SetPadding(0, 0, 0, MAP_ICON_ROW_TEXT_TOP);
		testValues[i] = testLines[i]->Add(new Paragraphhook(testLines[i]->GetContent(), 0, 0, ""),
			Rule::Grow());
	}
	Texthook* unnamed;
	testActionsRow = testRow("", &unnamed);
	Flexhook* actions = testActionsRow->Add(new Flexhook(testActionsRow->GetContent(), Flexhook::Row));
	actions->SetGap(Tokens::Space::S);
	auto button = [&](const char* text, std::function<void()> clicked) {
		Buttonhook* made = actions->Add(new Buttonhook(actions->GetContent(), 0, 0,
			Tokens::Size::Control, std::string(text)));
		made->SetOnClick(clicked);
		return made;
	};
	testGoAction = button("Go to the rule", [this]() {
		if (testTrace.judged && testTrace.forge)
			GoToRule(testTrace.group, testTrace.rule);
	});
	testCopyAction = button("Copy to your items", [this]() { wantCopyTest = true; });

	// Last, so their lists are drawn over everything else in the tab.
	form->BuildPicker();
	testForm->BuildPicker();

	Measure();
}

// The options the box offers, and after them the one held where it is a colour
// with no name here.
void ItemPanel::FillNotifyOptions(int held) {
	std::vector<std::string> options;
	notifyValues.clear();
	options.push_back(NotifyDefaultLabel);
	notifyValues.push_back(NotifyDefault);
	options.push_back(NotifyOffLabel);
	notifyValues.push_back(NotifyOff);
	for (int color = 0; color < NotifyColorCount; color++) {
		options.push_back(NotifyColorLabels[color]);
		notifyValues.push_back(color);
	}
	std::vector<int>::iterator found = std::find(notifyValues.begin(), notifyValues.end(), held);
	if (found == notifyValues.end()) {
		options.push_back("Colour " + std::to_string(held));
		notifyValues.push_back(held);
		found = notifyValues.end() - 1;
	}
	notifyIndex = (unsigned int)(found - notifyValues.begin());
	notifyBox->SetOptions(options);
}

// The sounds the box offers, and after them the one held where it is one with
// no name here or a file the folder does not hold.
void ItemPanel::FillSoundOptions(unsigned int held) {
	unsigned int frame = ComboWidth({ "" });
	unsigned int room = lookWidth > frame ? lookWidth - frame : 0;
	auto named = [room](unsigned int sound) {
		std::string label = DropSounds::Label(sound);
		if (sound < DropSounds::FirstFile)
			return label;
		return Texthook::Fit(label, room, Tokens::Type::Body);
	};
	std::vector<std::string> options;
	soundValues.clear();
	options.push_back(named(0));
	soundValues.push_back(0);
	for (const DropSounds::Named& offered : DropSounds::Offered()) {
		options.push_back(named(offered.number));
		soundValues.push_back(offered.number);
	}
	std::vector<unsigned int>::iterator found =
		std::find(soundValues.begin(), soundValues.end(), held);
	if (found == soundValues.end()) {
		options.push_back(named(held));
		soundValues.push_back(held);
		found = soundValues.end() - 1;
	}
	soundRevision = DropSounds::FolderRevision();
	soundIndex = (unsigned int)(found - soundValues.begin());
	soundBox->SetOptions(options);
}

void ItemPanel::FillTierOptions() {
	std::vector<std::string> options;
	options.push_back("None");
	for (const Tier& each : model.tiers)
		options.push_back(each.name);
	tierBox->SetOptions(options);
	tierWidth = (std::max)(ComboWidth(options), (unsigned int)IP_INPUT_MIN);
	SizeLookChoices();
}

// The look's dropdowns of a name end in one column, at the widest of them. The
// files' names are cut to it, so that a long one does not push the look's
// fields out of their two columns.
void ItemPanel::SizeLookChoices() {
	unsigned int width = (std::max)(tierWidth, (std::max)(notifyWidth, soundWidth));
	if (width == lookWidth)
		return;
	lookWidth = width;
	Combohook* boxes[] = { tierBox, notifyBox, soundBox };
	for (Combohook* box : boxes)
		box->SetXSize(lookWidth);
	FillSoundOptions(HeldSound());
}

unsigned int ItemPanel::HeldSound() {
	return soundIndex < soundValues.size() ? soundValues[soundIndex] : 0;
}

// Says why the sound held would not be heard, and whether there is anything to
// say. Off is a choice, and a file that is not there is a problem.
bool ItemPanel::ShowSilence() {
	const unsigned int sound = HeldSound();
	const bool off = !ItemDisplay::DropSoundsEnabled();
	if (sound == 0 || (!off && (sound < DropSounds::FirstFile || DropSounds::InFolder(sound))))
		return false;
	silentText->SetText("%s", off ? IP_SOUNDS_OFF : IP_SOUND_MISSING);
	silentText->SetColor(off ? Tokens::Text::Muted : Tokens::Text::Danger);
	return true;
}

// The filter as something else left it: a revert, or a reload.
void ItemPanel::TakeModel() {
	list->CancelRename();
	CloseRowMenu();
	menuAsk = AskNothing;
	model = shared->Get();
	seenRevision = shared->Revision();
	modelStamp++;
	RefreshRules();

	bool there = false;
	switch (editingKind) {
	case TierKind: there = editingIndex < (int)model.tiers.size(); break;
	case PartKind: there = editingIndex < (int)model.nameParts.size(); break;
	case GroupKind: there = editingIndex < (int)model.groups.size(); break;
	case TestKind: there = editingIndex < (int)model.testItems.size(); break;
	case RuleKind:
		there = editingGroup < (int)model.groups.size() &&
			editingIndex < (int)model.groups[editingGroup].rules.size();
		break;
	default: break;
	}
	if (!there) {
		LoadNothing();
		if (KeepsPick())
			list->SelectFirst();
	} else if (editingKind == TierKind) {
		LoadTier(editingIndex);
	} else if (editingKind == PartKind) {
		LoadPart(editingIndex);
	} else if (editingKind == GroupKind) {
		LoadGroup(editingIndex);
	} else if (editingKind == TestKind) {
		LoadTest(editingIndex);
	} else {
		LoadRule(editingGroup, editingIndex);
	}
}

// Hands the model over, and takes it back in the form it is kept in.
void ItemPanel::Commit() {
	shared->Set(model);
	model = shared->Get();
	seenRevision = shared->Revision();
	modelStamp++;
	RefreshRules();
}

// Makes a change to one thing, in the model and in what is shared, as
// ItemForge::Shared::Change() has it. The rules' labels are left as they are, for
// whoever changes a rule to see to. Where the filter has been changed by something
// else nothing is done, and it is taken as the tab next syncs.
bool ItemPanel::Change(Shared::List list, const std::function<void(Filter&)>& change) {
	if (!shared->Change(list, change, seenRevision))
		return false;
	change(model);
	modelStamp++;
	labelsStamp = modelStamp;
	return true;
}

// The rule in hand.
void ItemPanel::ChangeRule(const ItemForge::Rule& changed) {
	const bool listed = RulesListed();
	if (changed.enabled != model.groups[editingGroup].rules[editingIndex].enabled)
		list->KeepShown(list->GetSelected());
	if (!Change(Shared::Groups, [&](Filter& filter) {
				filter.groups[editingGroup].rules[editingIndex] = changed;
			}))
		return;
	const int flat = FlatIndex(editingGroup, editingIndex);
	ruleLabels[flat] = RuleLabel(changed, changed.name.empty() ?
		ConditionSaid(changed.condition) : std::string());
	if (listed)
		Relist(RuleRow(flat));
}

// Whether the list has the rows of the groups and the rules as they are now.
bool ItemPanel::RulesListed() const {
	return view == RulesView && rowsView == view && rowsModel == modelStamp;
}

// Gives the list the one row a change has altered, where it had them all before it.
void ItemPanel::Relist(const MarkerListRow& row) {
	list->SetRow(row);
	rowsModel = modelStamp;
}

void ItemPanel::RefreshRules() {
	EnsureItemEntries();
	if (labelsStamp == modelStamp && labelsFrom == itemEntriesFrom)
		return;
	if (labelsFrom != itemEntriesFrom)
		conditionsSaid.clear();
	labelsStamp = modelStamp;
	labelsFrom = itemEntriesFrom;
	ruleAt.clear();
	ruleLabels.clear();
	// Only what the rules still ask is kept.
	std::unordered_map<std::string, std::string> said;
	for (unsigned int g = 0; g < model.groups.size(); g++) {
		for (unsigned int r = 0; r < model.groups[g].rules.size(); r++) {
			const ItemForge::Rule& rule = model.groups[g].rules[r];
			ruleAt.push_back({ g, r });
			if (!rule.name.empty()) {
				ruleLabels.push_back(RuleLabel(rule, std::string()));
				continue;
			}
			std::unordered_map<std::string, std::string>::iterator known =
				said.find(rule.condition);
			if (known == said.end())
				known = said.insert({ rule.condition, ConditionSaid(rule.condition) }).first;
			ruleLabels.push_back(RuleLabel(rule, known->second));
		}
	}
	conditionsSaid.swap(said);
}

// What a condition asks, its items by their names.
std::string ItemPanel::ConditionSaid(const std::string& condition) {
	std::unordered_map<std::string, std::string>::iterator known =
		conditionsSaid.find(condition);
	if (known != conditionsSaid.end())
		return known->second;
	std::string said = ItemNames::Describe(itemEntries, ConditionRows::Read(condition),
		SaidItems, ConditionForm::GameNames());
	conditionsSaid[condition] = said;
	return said;
}

int ItemPanel::FlatIndex(int inGroup, int index) const {
	for (unsigned int flat = 0; flat < ruleAt.size(); flat++)
		if ((int)ruleAt[flat].first == inGroup && (int)ruleAt[flat].second == index)
			return (int)flat;
	return -1;
}

// The group a new rule is meant for: the one picked, or the one the rule picked
// is in, or the last.
unsigned int ItemPanel::TargetGroup() const {
	const Held held = Find(list->GetSelected());
	if (held.kind == GroupKind)
		return (unsigned int)held.index;
	if (held.kind == RuleKind)
		return (unsigned int)held.group;
	return model.groups.empty() ? 0 : (unsigned int)model.groups.size() - 1;
}

void ItemPanel::InsertRule(const ItemForge::Rule& added, int group, int index) {
	std::vector<ItemForge::Rule>& into = model.groups[group].rules;
	into.insert(into.begin() + index, added);
	Commit();
	ShowEveryRule();
	Pick(RuleId(FlatIndex(group, index)));
	LoadRule(group, index);
}

// Puts a rule first or last in the group in hand, or as near under that as nothing
// locked is in the way of, as one that can still be taken back out. A group is made
// for it where no other can have it.
void ItemPanel::CreateRule(const ItemForge::Rule& added, bool first) {
	const int from = list->GetSelected();
	const unsigned int meant = TargetGroup();
	const RulePlace at = PlaceForRule(model, meant, first);
	const bool made = at.group == model.groups.size();
	if (made) {
		ItemForge::Group holder;
		holder.name = IP_RULES_GROUP;
		model.groups.push_back(holder);
	}
	InsertRule(added, (int)at.group, (int)at.index);
	creating = true;
	createdFrom = from;
	createdGroup = made;
	if (at.group != meant)
		Toasthook::Show("Added to " + GroupLabel(model.groups[at.group]) + ", under what is locked");
}

// What is in hand is one just made, with the row from picked before it.
void ItemPanel::BeginCreating(int from) {
	creating = true;
	createdFrom = from;
	createdGroup = false;
}

// Takes what is in hand back out, a rule with the group that was made to hold it,
// and picks what was picked before it was made, or with that gone what deleting
// it would leave picked.
void ItemPanel::CancelCreating() {
	const int inGroup = editingGroup, index = editingIndex, from = createdFrom;
	if (editingKind == TierKind || editingKind == PartKind) {
		int left;
		if (editingKind == TierKind) {
			model.tiers.erase(model.tiers.begin() + index);
			left = (int)model.tiers.size();
		} else {
			model.nameParts.erase(model.nameParts.begin() + index);
			left = (int)model.nameParts.size();
		}
		Commit();
		LoadNothing();
		const int next = (std::min)(index, left - 1);
		Pick(Find(from).kind != NoKind ? from : next >= 0 ? PlaceId(next) : -1);
		return;
	}
	const bool withGroup = createdGroup && model.groups[inGroup].rules.size() == 1;
	std::vector<ItemForge::Rule>& rules = model.groups[inGroup].rules;
	rules.erase(rules.begin() + index);
	if (withGroup) {
		model.groups.erase(model.groups.begin() + inGroup);
		Commit();
		CloseFoldGap(inGroup);
	} else {
		Commit();
	}
	LoadNothing();
	if (Find(from).kind != NoKind) {
		Pick(from);
	} else if (withGroup) {
		Pick(-1);
	} else {
		int next = (std::min)(index, (int)model.groups[inGroup].rules.size() - 1);
		Pick(next >= 0 ? RuleId(FlatIndex(inGroup, next)) : PlaceId(inGroup));
	}
}

// Brings another part of the filter into the list, with whatever was last
// picked there picked again.
void ItemPanel::ShowView(unsigned int next) {
	if (next == view)
		return;
	picked[view] = list->GetSelected();
	view = next;
	importing = false;
	LoadNothing();
	list->SetSelected(picked[view]);
}

void ItemPanel::Pick(int id) {
	picked[view] = id;
	list->SetSelected(id);
}

// For a row that has to be seen, as one just added is, whatever was searched for
// and whichever rules were shown.
void ItemPanel::ShowEveryRule() {
	showing = MarkerListhook::ShowAll;
	list->SetShowing(MarkerListhook::ShowAll);
	searchBox->Clear();
	searchBox->SetFocused(false);
	list->SetSearch(std::string());
}

// A fold goes by its group's place, so it is moved along with its group.
void ItemPanel::MoveFolds(unsigned int from, unsigned int to) {
	std::vector<char> folds;
	for (int g = 0; g < (int)model.groups.size(); g++)
		folds.push_back(list->IsFolded(PlaceId(g)));
	ListDrag::Move(folds, from, to);
	for (int g = 0; g < (int)folds.size(); g++)
		list->SetFolded(PlaceId(g), folds[g] != 0);
}

// Each group after the one removed is a place nearer the top.
void ItemPanel::CloseFoldGap(int removed) {
	for (int g = removed; g < (int)model.groups.size(); g++)
		list->SetFolded(PlaceId(g), list->IsFolded(PlaceId(g + 1)));
	list->SetFolded(PlaceId((int)model.groups.size()), false);
}

void ItemPanel::DropFocus() {
	Inputhook* boxes[] = { nameBox, labelBox, descriptionBox, partDescriptionBox, textBox,
		importBox };
	for (Inputhook* box : boxes)
		box->SetFocused(false);
	form->Close();
	testForm->Close();
}

// Whatever is taken up next is read from the top of its page.
void ItemPanel::LoadNothing() {
	DropFocus();
	creating = false;
	editingKind = NoKind;
	editingIndex = editingGroup = -1;
	previewStamp = 0;
	editPage->ToTop();
}

// Every item the game has and every kind of item, by name. Listed again when
// the game has more items than it did, or more stats with a name, as its tables
// are read one after another. What is said of a condition is worked out again with
// them, as it names both.
void ItemPanel::EnsureItemEntries() {
	const size_t known = ItemAttributeMap.size() + GameStats::All().size();
	if (!itemEntries.empty() && itemEntriesFrom == known)
		return;
	itemEntriesFrom = known;
	std::vector<std::pair<std::string, std::string>> items;
	for (const std::pair<const std::string, ItemAttributes*>& item : ItemAttributeMap)
		if (item.second)
			items.push_back({ item.first, item.second->name });
	itemEntries = ItemNames::Build(items);
}

// Writes a look into the controls that show one, for the parts named: all of
// them as a tier or a rule is taken up, and afterwards the parts a rule leaves
// to its tier, which follow the tier.
void ItemPanel::ShowLook(const Look& look, unsigned int parts) {
	if (parts & Label)
		ShowText(labelBox, look.label);
	if (parts & PingLevel)
		pingIndex = look.pingLevel;
	if (parts & Notify) {
		if (notifyIndex >= notifyValues.size() || notifyValues[notifyIndex] != look.notify)
			FillNotifyOptions(look.notify);
	}
	if (parts & NoTracking)
		tracked = !look.noTracking;
	if (parts & ItemForge::Sound) {
		if (soundRevision != DropSounds::FolderRevision() || soundIndex >= soundValues.size() ||
				soundValues[soundIndex] != look.sound)
			FillSoundOptions(look.sound);
	}
}

void ItemPanel::LoadTier(int index) {
	LoadNothing();
	editingKind = TierKind;
	editingIndex = index;

	tier = model.tiers[index];
	FillBox(nameBox, tier.name);
	ShowLook(tier.look, AllParts);
}

void ItemPanel::LoadGroup(int index) {
	LoadNothing();
	editingKind = GroupKind;
	editingIndex = index;

	group = model.groups[index];
	group.rules.clear();
	enabled = group.enabled;
	FillBox(nameBox, group.name);
}

void ItemPanel::LoadPart(int index) {
	LoadNothing();
	editingKind = PartKind;
	editingIndex = index;

	part = model.nameParts[index];
	enabled = part.enabled;
	changeIndex = part.change;
	FillBox(nameBox, part.name);
	FillBox(partDescriptionBox, part.description);
	FillBox(textBox, part.change == Colour ? std::string() : part.text);
	colorIndex = 0;
	const std::vector<std::string>& colors = ColorNames();
	for (unsigned int i = 0; i < colors.size(); i++)
		if (part.change == Colour && colors[i] == part.text)
			colorIndex = i;
	form->Load(part.condition);
}

void ItemPanel::LoadTest(int index) {
	LoadNothing();
	editingKind = TestKind;
	editingIndex = index;

	const TestItem& test = model.testItems[index];
	FillBox(nameBox, test.name);
	testForm->Load(test.item);
}

void ItemPanel::LoadRule(int inGroup, int index) {
	LoadNothing();
	editingKind = RuleKind;
	editingGroup = inGroup;
	editingIndex = index;

	rule = model.groups[inGroup].rules[index];
	enabled = rule.enabled;
	doesIndex = rule.hide ? 1 : 0;
	FillBox(nameBox, rule.name);
	FillBox(descriptionBox, rule.description);
	form->Load(rule.condition);

	FillTierOptions();
	tierIndex = 0;
	for (unsigned int i = 0; i < model.tiers.size(); i++)
		if (model.tiers[i].name == rule.tier)
			tierIndex = i + 1;

	bool tiered = !rule.tier.empty();
	ownLabel = !tiered || (rule.sets & Label);
	ownPing = !tiered || (rule.sets & PingLevel);
	ownNotify = !tiered || (rule.sets & Notify);
	ownTracking = !tiered || (rule.sets & NoTracking);
	ownSound = !tiered || (rule.sets & ItemForge::Sound);

	// What the rule does to the marker, as the editor of a style laid over
	// another holds it. A rule in no tier has a marker that is all its own.
	Look resolved = Resolve(model, rule);
	ruleStyle = resolved.marker;
	ruleSetsIcon = tiered && (rule.sets & Icon) != 0;
	ruleLine = !tiered || !(rule.sets & Line) ? MapIconOverride::LineUnchanged :
		rule.look.marker.line ? MapIconOverride::LineOn : MapIconOverride::LineOff;
	ShowLook(resolved, AllParts);
}

// Puts what the controls hold into what is in hand, unless that is locked.
void ItemPanel::Collect() {
	const bool locked = Locked(InHandNow());
	switch (editingKind) {
	case TierKind: CollectTier(); break;
	case PartKind: CollectPart(); break;
	case TestKind: CollectTest(); break;
	case GroupKind:
		if (!locked)
			CollectGroup();
		break;
	case RuleKind:
		if (!locked)
			CollectRule();
		FollowTier();
		break;
	default: break;
	}
}

void ItemPanel::CollectTier() {
	Tier kept = model.tiers[editingIndex];
	kept.look.marker = tier.look.marker;
	kept.look.label = labelBox->GetText();
	kept.look.pingLevel = pingIndex;
	if (notifyIndex < notifyValues.size())
		kept.look.notify = notifyValues[notifyIndex];
	kept.look.noTracking = !tracked;
	if (soundIndex < soundValues.size())
		kept.look.sound = soundValues[soundIndex];
	NormalizeLook(kept.look);

	// A name another tier has, or no name, is not taken: the tier keeps the one
	// it had, and its box says so once it is left.
	std::string typed = Trim(nameBox->GetText());
	const std::string had = kept.name;
	const bool renamed = !typed.empty() && typed != had && !FindTier(model, typed);
	if (renamed || !(kept == model.tiers[editingIndex]))
		Change(Shared::Tiers, [&](Filter& filter) {
			filter.tiers[editingIndex] = kept;
			if (renamed)
				RenameTier(filter, had, typed);
		});
	ShowText(nameBox, model.tiers[editingIndex].name);
	// The marker is left as the editor holds it, which is what it edits.
	MapIconStyle marker = tier.look.marker;
	tier = model.tiers[editingIndex];
	tier.look.marker = marker;
}

void ItemPanel::CollectGroup() {
	const std::string name = Trim(nameBox->GetText());
	const ItemForge::Group& now = model.groups[editingIndex];
	if (name != now.name || enabled != now.enabled) {
		// Switching it changes the rows of every rule in it as well.
		const bool alone = RulesListed() && enabled == now.enabled;
		if (enabled != now.enabled)
			list->KeepShown(list->GetSelected());
		if (Change(Shared::Groups, [&](Filter& filter) {
					filter.groups[editingIndex].name = name;
					filter.groups[editingIndex].enabled = enabled;
				}) && alone)
			Relist(GroupRow(editingIndex));
	}
	group.name = model.groups[editingIndex].name;
	group.enabled = model.groups[editingIndex].enabled;
}

void ItemPanel::CollectPart() {
	NamePart kept = model.nameParts[editingIndex];
	kept.name = Trim(nameBox->GetText());
	kept.enabled = enabled;
	kept.description = partDescriptionBox->GetText();
	form->Collect(kept.condition);

	// A colour is picked from the colours there are; anything else is written, and
	// is carried over as far as it still says something.
	const std::vector<std::string>& colors = ColorNames();
	if (changeIndex != kept.change) {
		const std::string had = kept.change == Colour ? kept.text : textBox->GetText();
		const std::string carried = CarryText(kept.change, changeIndex, had);
		if (carried != textBox->GetText())
			FillBox(textBox, carried);
		if (changeIndex == Colour || kept.change == Colour)
			colorIndex = 0;
	}
	kept.change = changeIndex;
	kept.text = changeIndex == Colour ?
		(colorIndex < colors.size() ? colors[colorIndex] : std::string()) : textBox->GetText();

	Normalize(kept);
	if (!(kept == model.nameParts[editingIndex]))
		Change(Shared::NameParts,
			[&](Filter& filter) { filter.nameParts[editingIndex] = kept; });
	part = model.nameParts[editingIndex];
}

void ItemPanel::CollectTest() {
	TestItem kept = model.testItems[editingIndex];
	kept.name = Trim(nameBox->GetText());
	testForm->Collect(kept.item);
	if (testForm->TakeName(kept.name))
		FillBox(nameBox, kept.name);

	Normalize(kept);
	if (!(kept == model.testItems[editingIndex]))
		Change(Shared::TestItems,
			[&](Filter& filter) { filter.testItems[editingIndex] = kept; });
}

void ItemPanel::CollectRule() {
	ItemForge::Rule kept = model.groups[editingGroup].rules[editingIndex];
	kept.name = Trim(nameBox->GetText());
	kept.enabled = enabled;
	kept.hide = doesIndex == 1;
	kept.description = descriptionBox->GetText();
	form->Collect(kept.condition);

	std::string chosen = tierIndex > 0 && tierIndex <= model.tiers.size() ?
		model.tiers[tierIndex - 1].name : std::string();
	bool retiered = chosen != kept.tier;
	if (retiered) {
		// Out of a tier the rule keeps the look it had, as its own. Into one from
		// none it takes the tier's look whole, which is what a tier is for.
		if (chosen.empty()) {
			kept.look = Resolve(model, kept);
			kept.sets = AllParts;
		} else if (kept.tier.empty()) {
			kept.sets = 0;
		}
		kept.tier = chosen;
	} else {
		bool tiered = !kept.tier.empty();
		unsigned int sets = 0;
		Look look = kept.look;
		if (!tiered || ownLabel) {
			sets |= Label;
			look.label = labelBox->GetText();
		}
		if (!tiered || ownPing) {
			sets |= PingLevel;
			look.pingLevel = pingIndex;
		}
		if (!tiered || ownNotify) {
			sets |= Notify;
			if (notifyIndex < notifyValues.size())
				look.notify = notifyValues[notifyIndex];
		}
		if (!tiered || ownTracking) {
			sets |= NoTracking;
			look.noTracking = !tracked;
		}
		if (!tiered || ownSound) {
			sets |= ItemForge::Sound;
			if (soundIndex < soundValues.size())
				look.sound = soundValues[soundIndex];
		}
		if (!tiered) {
			look.marker = ruleStyle;
		} else {
			if (ruleSetsIcon) {
				sets |= Icon;
				look.marker.icon = ruleStyle.icon;
				look.marker.size = ruleStyle.size;
				look.marker.fillColor = ruleStyle.fillColor;
				look.marker.fillOpacity = ruleStyle.fillOpacity;
				look.marker.borderColor = ruleStyle.borderColor;
				look.marker.borderOpacity = ruleStyle.borderOpacity;
				look.marker.borderWidth = ruleStyle.borderWidth;
			}
			if (ruleLine == MapIconOverride::LineOn) {
				sets |= Line;
				look.marker.line = true;
				look.marker.lineColor = ruleStyle.lineColor;
				look.marker.lineOpacity = ruleStyle.lineOpacity;
			} else if (ruleLine == MapIconOverride::LineOff) {
				sets |= Line;
				look.marker.line = false;
			}
		}
		kept.sets = tiered ? sets : (unsigned int)AllParts;
		kept.look = look;
	}

	Normalize(model, kept);
	if (kept != model.groups[editingGroup].rules[editingIndex])
		ChangeRule(kept);
	if (retiered) {
		// The controls are filled again from what the rule now is, which is no
		// less one just made.
		const bool made = creating;
		LoadRule(editingGroup, editingIndex);
		creating = made;
	}
}

// What the rule in hand leaves to its tier follows the tier, and cannot be set.
void ItemPanel::FollowTier() {
	rule = model.groups[editingGroup].rules[editingIndex];
	const Tier* in = rule.tier.empty() ? NULL : FindTier(model, rule.tier);
	ruleBase = in ? in->look.marker : Look().marker;
	unsigned int followed = 0;
	if (in) {
		followed = (ownLabel ? 0 : Label) | (ownPing ? 0 : PingLevel) |
			(ownNotify ? 0 : Notify) | (ownTracking ? 0 : NoTracking) |
			(ownSound ? 0 : ItemForge::Sound);
	}
	ShowLook(Resolve(model, rule), followed);
	labelBox->SetEnabled(!in || ownLabel);
	pingBox->SetEnabled(!in || ownPing);
	notifyBox->SetEnabled(!in || ownNotify);
	trackedCheck->SetEnabled(!in || ownTracking);
	soundBox->SetEnabled(!in || ownSound);
}

// Opens the import page, with a group to bring lines into that is the one in hand
// where there is one, and the filter the game is using to read from.
void ItemPanel::BeginImporting() {
	DropFocus();
	importing = true;
	importSubmitted = importCancelled = false;
	importPicked = list->GetSelected();

	const Held held = Find(importPicked);
	FillImportGroups(held.kind == GroupKind ? held.index : held.kind == RuleKind ? held.group : -1);

	const std::vector<std::string> files = FilterSource::Options(BH::itemFilterSource);
	importFileBox->SetOptions(files);
	importFileBox->SetXSize((std::min)(ComboWidth(files), (unsigned int)IP_IMPORT_COMBO_MAX));
	importFileIndex = (unsigned int)(std::find(files.begin(), files.end(), BH::itemFilterSource) -
		files.begin());
	if (importFileIndex >= files.size())
		importFileIndex = 0;

	importEnabled = true;
	importCommented = false;
	importShow = ShowAll;
	importTicked = -1;
	importEntries.clear();
	importReadFrom.clear();
	importTyped.clear();
	importReadStamp = 0;
	importReads++;
	importTicks++;
	wantNameFocus = true;
}

// Offers a new group and those that can be added to, which are the ones with nothing
// locked in the way, with the one chosen picked where it is among them.
void ItemPanel::FillImportGroups(int chosen) {
	importGroupsStamp = modelStamp;
	importGroups.clear();
	importIntoIndex = 0;
	std::vector<std::string> names(1, IP_IMPORT_NEW_GROUP);
	for (unsigned int g = 0; g < model.groups.size(); g++) {
		if (!CanPutRule(model, { g, (unsigned int)model.groups[g].rules.size() }))
			continue;
		names.push_back(GroupLabel(model.groups[g]));
		importGroups.push_back((int)g);
		if ((int)g == chosen)
			importIntoIndex = (unsigned int)importGroups.size();
	}
	importIntoBox->SetOptions(names);
	importIntoBox->SetXSize((std::min)(ComboWidth(names), (unsigned int)IP_IMPORT_COMBO_MAX));
}

// Reads the lines again wherever what they come from has changed, or the model
// they are judged against has. What is typed is left to settle first.
void ItemPanel::ReadImportSource() {
	std::string from;
	if (importSource == FromPaste) {
		from = importBox->GetText();
		if (from != importTyped) {
			importTyped = from;
			importTypedTick = GetTickCount();
		}
		if (!Trim(from).empty() && GetTickCount() - importTypedTick < IP_IMPORT_SETTLE)
			return;
	} else {
		const std::vector<std::string> files = importFileBox->GetOptions();
		if (importFileIndex < files.size())
			from = files[importFileIndex];
	}
	if (importSource == importReadSource && from == importReadFrom && modelStamp == importReadStamp)
		return;
	importReadSource = importSource;
	importReadFrom = from;
	importReadStamp = modelStamp;

	std::string text;
	if (importSource == FromPaste) {
		text = from;
		importEmpty = Trim(from).empty() ? IP_IMPORT_EMPTY : IP_IMPORT_NO_LINES;
	} else {
		const std::string file = FilterSource::FileOf(from);
		std::ifstream in(BH::path + file, std::ios::binary);
		std::ostringstream read;
		if (in)
			read << in.rdbuf();
		text = read.str();
		importEmpty = in ? "No ItemDisplay lines in " + file + "." : "Could not read " + file + ".";
	}
	// A filter file's own ConditionGroup lines are the only ones it was written
	// against. Pasted lines are most likely from the filter the game is using.
	importEntries = ReadImport(text, model, importSource == FromPaste ? condition_group :
		std::map<std::string, std::string>(), ItemDisplay::FilterSettings());
	importAnyCommented = false;
	for (ImportEntry& entry : importEntries) {
		importAnyCommented |= entry.commentedOut;
		if (entry.commentedOut && entry.status == ImportEntry::Ready)
			entry.take = importCommented;
	}
	importCommentedTaken = importCommented;
	importReads++;
	importTicks++;
}

// The group lines with no heading go into, -1 for a new one.
int ItemPanel::ImportInto() {
	return importIntoIndex > 0 && importIntoIndex <= importGroups.size() ?
		importGroups[importIntoIndex - 1] : -1;
}

// What a new group of lines with no heading is called: the filter file's name,
// where they were read from one.
std::string ItemPanel::ImportUnheaded() {
	if (importSource != FromFile)
		return IP_IMPORT_GROUP;
	std::string file = FilterSource::FileOf(importReadFrom);
	size_t slash = file.find_last_of("\\/");
	if (slash != std::string::npos)
		file.erase(0, slash + 1);
	size_t dot = file.find_last_of('.');
	if (dot != std::string::npos && dot > 0)
		file.erase(dot);
	return file.empty() ? std::string(IP_IMPORT_GROUP) : file;
}

// Gives the table a row for each line it shows, which are those of the sort asked
// for, without those commented out while they are left out, under the headings they
// are under. The line picked stays picked while it is still one of them.
void ItemPanel::ShowImportRows() {
	const bool again = importShownReads != importReads;
	if (!again && importShownAs == importShow && importShownCommented == importCommented)
		return;
	const int picked = again ? -1 : PickedImport();
	importShownReads = importReads;
	importShownAs = importShow;
	importShownCommented = importCommented;
	importShowChoice->SetOptions(ImportShowLabels(importEntries, importCommented));

	int pickedRow = -1;
	importShown.clear();
	std::vector<TableRow> rows;
	std::vector<std::string> headings;
	bool headed = false;
	const std::string unheaded = ImportUnheaded();
	for (unsigned int i = 0; i < importEntries.size(); i++) {
		const ImportEntry& entry = importEntries[i];
		if (!IsListed(entry, (ImportShow)importShow, importCommented))
			continue;
		if ((int)i == picked)
			pickedRow = (int)importShown.size();
		importShown.push_back(i);
		const bool part = entry.imported.kind == Imported::IsNamePart;
		const std::string& name = part ? entry.imported.part.name : entry.imported.rule.name;
		const std::string& condition = part ? entry.imported.part.condition :
			entry.imported.rule.condition;

		TableRow row;
		// One that cannot be taken has no box to tick.
		row.push_back(entry.status == ImportEntry::Ready ? TableCell().Ticked(entry.take) : TableCell());
		row.push_back(TableCell(std::to_string(entry.line)).Numbered((int)entry.line));
		row.push_back(TableCell(entry.status == ImportEntry::Refused ? std::string() : name));
		row.push_back(TableCell(entry.status == ImportEntry::Refused ? entry.text : condition));
		if (entry.status == ImportEntry::Ready)
			row.push_back(TableCell(ImportBecomes(entry)));
		else if (entry.status == ImportEntry::Refused)
			row.push_back(TableCell(entry.reason).Colored(Tokens::Text::Danger));
		else
			row.push_back(TableCell(entry.reason));
		rows.push_back(row);
		headings.push_back(entry.heading.empty() ? unheaded : entry.heading);
		headed |= !entry.heading.empty();
	}
	importTable->SetEmptyText(importEntries.empty() ? importEmpty :
		std::string(ImportNoneShown[importShow]));
	importTable->SetRows(rows, headed ? TableRows::Runs(headings) : std::vector<TableSection>());
	importTable->SetSelectedRow(pickedRow);
}

// The entry picked in the table, or -1 for none.
int ItemPanel::PickedImport() {
	const int row = importTable->GetSelectedRow();
	if (row < 0 || row >= (int)importShown.size() || importShown[row] >= importEntries.size())
		return -1;
	return (int)importShown[row];
}

// Says what there is to say of the line picked, again only where another is picked
// or what is taken has changed, since a name part taken changes what items are called.
void ItemPanel::ShowImportDetail() {
	const int picked = PickedImport();
	if (picked == importDetailed && importDetailTicks == importTicks)
		return;
	if (picked != importDetailed)
		importPage->SetScrollRow(0);
	importDetailed = picked;
	importDetailTicks = importTicks;
	if (picked < 0)
		return;

	const ImportEntry& entry = importEntries[picked];
	const bool refused = entry.status == ImportEntry::Refused;
	const bool onPart = entry.imported.kind == Imported::IsNamePart;
	const ItemForge::Rule& read = entry.imported.rule;
	const NamePart& readPart = entry.imported.part;
	std::string (&said)[ImportLineCount] = importSaid;
	for (std::string& each : said)
		each.clear();
	said[ImportWritten] = entry.text;
	if (refused) {
		said[ImportWrong] = entry.reason;
	} else {
		const std::string& condition = onPart ? readPart.condition : read.condition;
		said[ImportAsks] = ConditionSaid(condition);
		said[ImportMakes] = ImportBecomes(entry);
		said[ImportDescribes] = onPart ? readPart.description : read.description;
		if (entry.status == ImportEntry::AlreadyIn)
			said[ImportLeftOut] = entry.reason;
	}

	ItemForge::Rule shownRule;
	Filter shownModel;
	shownModel.tiers = model.tiers;
	shownModel.nameParts = onPart ? model.nameParts : importParts;
	LookTile::Look look;
	look.color = Tokens::Text::Body;
	look.mapped = !onPart;
	if (!refused && onPart) {
		if (!readPart.text.empty())
			said[ImportMakes] += ". " + std::string(ChangeLabels[readPart.change]) + ": " + readPart.text;
		NamePart shownPart = readPart;
		shownPart.condition.clear();
		shownPart.enabled = true;
		shownModel.nameParts.push_back(shownPart);
	} else if (!refused && !read.hide) {
		const Look resolved = Resolve(model, read);
		shownRule = read;
		look.marker = resolved.marker;
		said[ImportMakes] += ", ping level " + std::to_string(resolved.pingLevel);
		if (resolved.notify == NotifyOff)
			said[ImportMakes] += ", not announced";
		else if (resolved.notify >= 0 && resolved.notify < NotifyColorCount)
			said[ImportMakes] += ", announced in " + ForgeCodec::Lower(NotifyColorLabels[resolved.notify]);
		if (resolved.noTracking)
			said[ImportMakes] += ", not counted as a drop";
	}

	if (!refused && !onPart && read.hide) {
		look.label = IP_HIDDEN_TEXT;
	} else if (!refused) {
		ItemSample::Sample sample(ConditionRows::Read(onPart ? readPart.condition : read.condition),
			LookUpItem);
		const ItemSample::Shown shown = ItemSample::Show(shownModel, shownRule, sample,
			ItemDisplay::FilterSettings());
		look.label = shown.label;
		look.color = shown.color;
	}

	for (int i = 0; i < ImportLineCount; i++)
		importValues[i].text->SetText(said[i]);
	importPictured = !refused;
	importTile->SetLook(look);
}

// Asks for the room what is said of the line picked comes to, which gives way to
// the table's least before the table does.
void ItemPanel::SizeImportDetail() {
	typedef Flexhook::Rule Rule;
	const unsigned int across = importForm->GetXSize(), gutter = importPage->GetGutterWidth();
	const unsigned int width = across > gutter ? across - gutter : 0;
	const unsigned int room = width > LabelWidth() ? width - LabelWidth() : 0;
	unsigned int tall = 0;
	for (int i = 0; i < ImportLineCount; i++) {
		importValues[i].text->Resize(room, 0);
		if (!importSaid[i].empty())
			tall += IP_IMPORT_ROW_PADDING + importValues[i].text->GetLineCount() * PARAGRAPH_LINE_HEIGHT;
	}
	importTile->Resize(room, 0);
	if (importPictured)
		tall += importTile->GetYSize();

	Rule rule = Rule::Fixed((int)(tall + IP_IMPORT_HEAD));
	rule.shrink = 1;
	rule.least = (int)((std::min)(tall, (unsigned int)IP_IMPORT_PAGE_MIN) + IP_IMPORT_HEAD);
	importForm->SetRule(importDetail, rule.Aligned(Flex::AlignStretch));
	importFields.Share(width);
}

// Puts the page where the room for it was laid, and gives it its rows again where
// what is said or the width it is said in has changed. The box switches on what it
// is given, so what it is not given is put away here.
void ItemPanel::ShowImportPage(bool shown) {
	importPage->SetActive(shown);
	if (!shown)
		return;
	importPage->SetBaseX(importDetailRegion->GetX() - tab->GetX());
	importPage->SetBaseY(importDetailRegion->GetY() - tab->GetY());
	importPage->SetSize(importDetailRegion->GetXSize(), importDetailRegion->GetYSize());

	const std::string key = std::to_string(importDetailed) + "/" + std::to_string(importDetailTicks) +
		"/" + std::to_string(LabelWidth()) + "/" + std::to_string(importPage->GetXSize());
	if (key == importPageKey)
		return;
	importPageKey = key;

	importPage->ClearRows();
	for (int i = 0; i < ImportLineCount; i++) {
		Paragraphhook* text = importValues[i].text;
		const bool said = !importSaid[i].empty();
		importLabels[i]->SetActive(said);
		text->SetActive(said);
		if (!said)
			continue;
		importPage->AddRow(MAP_ICON_ROW_TEXT_TOP);
		const unsigned int first = importPage->AddBanded(text, &importValues[i]);
		importPage->AddToRow(first, importLabels[i]);
		importPage->AddRow(IP_IMPORT_ROW_PADDING - MAP_ICON_ROW_TEXT_TOP);
		importLabels[i]->SetBaseY(importPage->GetRowY(first));
		text->SetBaseX(LabelWidth());
		text->SetBaseY(importPage->GetRowY(first));
	}
	importTileLabel->SetActive(importPictured);
	importTile->SetActive(importPictured);
	if (importPictured) {
		const unsigned int row = importPage->AddRow(importTile->GetYSize());
		importPage->AddToRow(row, importTileLabel);
		importPage->AddToRow(row, importTile);
		importTileLabel->SetBaseY(importPage->GetRowY(row) + importTile->GetTextInset());
		importTile->SetBaseX(LabelWidth());
		importTile->SetBaseY(importPage->GetRowY(row));
	}
}

// Leaves the page as it is to be found the next time, but for where the lines
// came from.
void ItemPanel::StopImporting() {
	importing = false;
	importBox->Clear();
	importBox->SetFocused(false);
	importEntries.clear();
	importShown.clear();
	importAdded = ImportAdded();
	importReadFrom.clear();
	importTyped.clear();
	importHeaded = importAnyCommented = false;
	importReads++;
	importTicks++;
}

// Keeps the lines read, what is taken of them and what that adds in step with the
// page, and adds them once that is confirmed.
void ItemPanel::DoImport() {
	if (importCancelled) {
		importCancelled = importSubmitted = false;
		StopImporting();
		return;
	}

	// Counted among the rows the table has, which are of the lines as last read.
	const int ticked = importTicked;
	importTicked = -1;
	if (ticked >= 0 && ticked < (int)importShown.size() && importShownReads == importReads) {
		ImportEntry& entry = importEntries[importShown[ticked]];
		if (entry.status == ImportEntry::Ready) {
			entry.take = !entry.take;
			importTable->SetRowTicked(ticked, entry.take);
			importTicks++;
		}
	}

	if (importGroupsStamp != modelStamp)
		FillImportGroups(ImportInto());
	ReadImportSource();
	if (importCommented != importCommentedTaken) {
		importCommentedTaken = importCommented;
		for (ImportEntry& entry : importEntries)
			if (entry.commentedOut && entry.status == ImportEntry::Ready)
				entry.take = importCommented;
		importTicks++;
	}

	// Worked out on a copy, so that what is said is what adding them does.
	const int into = ImportInto();
	if (importAddedTicks != importTicks || importAddedInto != into) {
		importAddedTicks = importTicks;
		importAddedInto = into;
		Filter trial = model;
		importAdded = AddImport(trial, importEntries, into, ImportUnheaded(), importEnabled);
		importParts = trial.nameParts;
		importHeaded = false;
		for (const ImportEntry& entry : importEntries)
			importHeaded |= entry.take && !entry.heading.empty();
		importSummary->SetText(importEntries.empty() ? std::string() :
			DescribeImport(importEntries, importAdded));
	}

	const bool submitted = importSubmitted;
	importSubmitted = false;
	if (!submitted || !CanConfirmInHand())
		return;

	const int partsBefore = (int)model.nameParts.size();
	const int rulesBefore = into >= 0 ? (int)model.groups[into].rules.size() : 0;
	const ImportAdded added = AddImport(model, importEntries, into, ImportUnheaded(),
		importEnabled);
	Commit();
	StopImporting();
	if (added.rules > 0) {
		ShowView(RulesView);
		ShowEveryRule();
		Pick(added.newGroups > 0 ? PlaceId(added.firstGroup) :
			RuleId(FlatIndex(added.firstGroup, rulesBefore)));
	} else {
		ShowView(NamesView);
		Pick(PlaceId(partsBefore));
	}
}

// A row of the list, as something of the model in the part of the filter the list
// is showing.
ItemPanel::Held ItemPanel::Find(int id) const {
	const int place = id - PlaceId(0), flat = id - RuleId(0);
	if (place < 0)
		return Held();
	if (view == TiersView && place < (int)model.tiers.size())
		return { TierKind, -1, place };
	if (view == NamesView && place < (int)model.nameParts.size())
		return { PartKind, -1, place };
	if (view == SimulatorView && place < (int)model.testItems.size())
		return { TestKind, -1, place };
	if (view == RulesView && flat >= 0 && flat < (int)ruleAt.size())
		return { RuleKind, (int)ruleAt[flat].first, (int)ruleAt[flat].second };
	if (view == RulesView && place < (int)model.groups.size())
		return { GroupKind, -1, place };
	return Held();
}

// NULL for what is always in use.
bool* ItemPanel::SwitchOf(const Held& held) {
	return held.kind == PartKind ? &model.nameParts[held.index].enabled :
		held.kind == GroupKind ? &model.groups[held.index].enabled :
		held.kind == RuleKind ? &model.groups[held.group].rules[held.index].enabled : NULL;
}

// What is in hand has its own switch, which is turned along with it.
void ItemPanel::DoSwitch(const Held& held) {
	bool* on = SwitchOf(held);
	if (!on)
		return;
	if (Stays(held)) {
		Toasthook::Show(WhyKept(held));
		return;
	}
	*on = !*on;
	if (IsInHand(held)) {
		enabled = *on;
		list->KeepShown(list->GetSelected());
	}
	Commit();
}

bool ItemPanel::Locked(const Held& held) const {
	return held.kind == GroupKind ? model.groups[held.index].locked :
		held.kind == RuleKind && IsLocked(model, { (unsigned int)held.group, (unsigned int)held.index });
}

bool ItemPanel::Stays(const Held& held) const {
	return held.kind == GroupKind ? HoldsLocked(model.groups[held.index]) : Locked(held);
}

// NULL for what cannot be locked by itself.
bool* ItemPanel::LockOf(const Held& held) {
	return held.kind == GroupKind ? &model.groups[held.index].locked :
		held.kind == RuleKind ? &model.groups[held.group].rules[held.index].locked : NULL;
}

// A rule in a locked group is left as it is, as its own lock would make no difference
// yet. What is in hand is let go of as it is locked: one just made is kept, and what
// was typed is put in it first.
void ItemPanel::DoLock(const Held& held) {
	if (!LockOf(held) || (held.kind == RuleKind && model.groups[held.group].locked))
		return;
	const bool inHand = IsInHand(held);
	if (inHand && !importing)
		Collect();
	bool* locked = LockOf(held);
	*locked = !*locked;
	Commit();
	if (inHand) {
		DropFocus();
		creating = false;
	}
}

// Why something that stays does.
std::string ItemPanel::WhyKept(const Held& held) const {
	if (held.kind == GroupKind)
		return model.groups[held.index].locked ? "This group is locked" : "A rule in this group is locked";
	return model.groups[held.group].locked ? "This rule's group is locked" : "This rule is locked";
}

// What is in hand has a box with its name in, which is given the new one along with
// it. A tier keeps its name where the one typed is nothing or another tier's.
void ItemPanel::DoRename(const Held& held, const std::string& typed) {
	if (Locked(held))
		return;
	const std::string name = Trim(typed);
	std::string* called = held.kind == PartKind ? &model.nameParts[held.index].name :
		held.kind == TestKind ? &model.testItems[held.index].name :
		held.kind == GroupKind ? &model.groups[held.index].name :
		held.kind == RuleKind ? &model.groups[held.group].rules[held.index].name : NULL;
	if (held.kind == TierKind) {
		if (name.empty() || !RenameTier(model, std::string(model.tiers[held.index].name), name))
			return;
	} else if (!called || *called == name) {
		return;
	} else {
		*called = name;
	}
	Commit();
	if (IsInHand(held))
		FillBox(nameBox, held.kind == TierKind ? model.tiers[held.index].name : name);
}

// What was asked of a row is done as the panel next draws, by when the row is the
// one in hand.
void ItemPanel::OpenMenu(int id, unsigned int x, unsigned int y) {
	const Held held = Find(id);
	if (held.kind == NoKind)
		return;
	const bool locked = Locked(held);
	std::vector<MenuItem> items(1, MenuItem("Rename", !locked));
	std::vector<MenuAsk> asks(1, AskRename);
	if (const bool* on = SwitchOf(held)) {
		items.push_back(MenuItem(*on ? "Disable" : "Enable", !Stays(held)));
		asks.push_back(AskSwitch);
	}
	if (LockOf(held)) {
		items.push_back(MenuItem(locked ? "Unlock" : "Lock",
			held.kind != RuleKind || !model.groups[held.group].locked));
		asks.push_back(AskLock);
	}
	if (held.kind == RuleKind) {
		const RulePlace from = { (unsigned int)held.group, (unsigned int)held.index };
		std::vector<std::string> names;
		std::vector<int> groups;
		for (int g = 0; g < (int)model.groups.size(); g++) {
			if (g == held.group || !CanMoveRule(model, from,
					{ (unsigned int)g, (unsigned int)model.groups[g].rules.size() }))
				continue;
			names.push_back(GroupLabel(model.groups[g]));
			groups.push_back(g);
		}
		items.push_back(MenuItem("Move to group", !groups.empty()).Opening(names, IP_GROUP_SEARCH_HINT,
			IP_GROUP_SEARCH_EMPTY, [this, id, groups](unsigned int option) {
				menuAsk = AskMove;
				menuRow = id;
				menuGroup = groups[option];
			}));
		asks.push_back(AskMove);
	}
	items.push_back(MenuItem("Delete", !Stays(held), true));
	asks.push_back(AskDelete);
	OpenRowMenu(x, y, items, [this, id, asks](unsigned int item) {
		menuAsk = asks[item];
		menuRow = id;
	});
}

// What was moved is picked. Where it is what is in hand it keeps what its controls
// hold, at its new place, and otherwise it is loaded from there.
void ItemPanel::DoMove(const MarkerListMove& move) {
	const int at = (int)move.at;
	Kind kind = NoKind;
	int index = move.id - PlaceId(0), inGroup = -1, toGroup = -1;
	if (view == TiersView && index >= 0 && (std::max)(index, at) < (int)model.tiers.size()) {
		kind = TierKind;
		ListDrag::Move(model.tiers, (unsigned int)index, move.at);
	} else if (view == NamesView && index >= 0 &&
			(std::max)(index, at) < (int)model.nameParts.size()) {
		kind = PartKind;
		ListDrag::Move(model.nameParts, (unsigned int)index, move.at);
	} else if (view == SimulatorView && index >= 0 &&
			(std::max)(index, at) < (int)model.testItems.size()) {
		kind = TestKind;
		ListDrag::Move(model.testItems, (unsigned int)index, move.at);
	} else if (view == RulesView && move.parent < 0 && index >= 0 &&
			(std::max)(index, at) < (int)model.groups.size()) {
		if (!CanMoveGroup(model, (unsigned int)index, move.at))
			return;
		kind = GroupKind;
		ListDrag::Move(model.groups, (unsigned int)index, move.at);
		MoveFolds((unsigned int)index, move.at);
	} else if (view == RulesView && move.parent >= 0) {
		const int flat = move.id - RuleId(0);
		toGroup = move.parent - PlaceId(0);
		if (flat < 0 || flat >= (int)ruleAt.size() || toGroup < 0 || toGroup >= (int)model.groups.size())
			return;
		kind = RuleKind;
		inGroup = (int)ruleAt[flat].first;
		index = (int)ruleAt[flat].second;
		if (!CanMoveRule(model, { (unsigned int)inGroup, (unsigned int)index },
				{ (unsigned int)toGroup, move.at }))
			return;
		std::vector<ItemForge::Rule>& from = model.groups[inGroup].rules;
		const ItemForge::Rule carried = from[index];
		from.erase(from.begin() + index);
		std::vector<ItemForge::Rule>& into = model.groups[toGroup].rules;
		into.insert(into.begin() + (std::min)((size_t)move.at, into.size()), carried);
	}
	if (kind == NoKind)
		return;

	Commit();
	// The rows are no longer the ones there were as what is in hand was made.
	createdFrom = -1;
	if (kind == editingKind && index == editingIndex && inGroup == editingGroup) {
		editingIndex = at;
		editingGroup = toGroup;
	} else {
		LoadNothing();
	}
	Pick(kind == RuleKind ? RuleId(FlatIndex(toGroup, at)) : PlaceId(at));
	list->KeepShown(list->GetSelected());
}

void ItemPanel::DoRequests() {
	int renamed;
	std::string typed;
	if (list->TakeRename(renamed, typed))
		DoRename(Find(renamed), typed);

	const MenuAsk asked = menuAsk;
	menuAsk = AskNothing;
	const Held of = Find(menuRow);
	if (asked == AskRename) {
		list->Rename(menuRow);
	} else if (asked == AskSwitch) {
		DoSwitch(of);
	} else if (asked == AskLock) {
		DoLock(of);
	} else if (asked == AskMove && of.kind == RuleKind && menuGroup < (int)model.groups.size()) {
		MarkerListMove to = {};
		to.id = menuRow;
		to.parent = PlaceId(menuGroup);
		to.at = (unsigned int)model.groups[menuGroup].rules.size();
		DoMove(to);
	} else if (asked == AskDelete && IsInHand(of)) {
		importing = false;
		AskToDeleteEditing();
	}

	const bool cancelled = createCancelled && creating, kept = createKept && creating;
	createCancelled = createKept = false;
	if (kept)
		creating = false;
	else if (cancelled)
		CancelCreating();

	MarkerListMove move;
	if (list->TakeMove(move))
		DoMove(move);
	int id;
	if (list->TakeSwitch(id))
		DoSwitch(Find(id));
	if (list->TakeRemove(id) && IsInHand(Find(id))) {
		importing = false;
		AskToDeleteEditing();
	}
	if (wantLock && !importing)
		DoLock(InHandNow());
	wantLock = false;

	const int ticked = groupTicked, clicked = groupClicked;
	groupTicked = groupClicked = -1;
	if (editingKind == GroupKind && !importing) {
		const int held = (int)model.groups[editingIndex].rules.size();
		if (ticked >= 0 && ticked < held)
			DoSwitch({ RuleKind, editingIndex, ticked });
		if (clicked >= 0 && clicked < held) {
			Pick(RuleId(FlatIndex(editingIndex, clicked)));
			list->KeepShown(list->GetSelected());
		}
	}
	unsigned int menuX, menuY;
	if (list->TakeMenu(id, menuX, menuY))
		OpenMenu(id, menuX, menuY);

	if (wantView >= 0)
		ShowView((unsigned int)wantView);
	wantView = -1;

	// Heard as the game loop next comes round, which is where a sound is made.
	if (wantPlay) {
		wantPlay = false;
		if (soundIndex < soundValues.size())
			ItemDisplay::PlaySoundSoon(soundValues[soundIndex]);
	}

	if (goToRule >= 0) {
		const int flat = FlatIndex(goToGroup, goToRule);
		goToGroup = goToRule = -1;
		if (flat >= 0) {
			importing = false;
			ShowView(RulesView);
			ShowEveryRule();
			Pick(RuleId(flat));
		}
	}

	if (wantImport) {
		wantImport = false;
		// Held down while its page is open, where a click would throw away
		// what was pasted.
		if (!importing)
			BeginImporting();
	}
	if (importing)
		DoImport();

	if (wantTest >= 0 && view == SimulatorView)
		Pick(wantTest);
	wantTest = -1;

	if (wantAddTest) {
		wantAddTest = false;
		AddTest(TestItem());
		testForm->FocusSearch();
	}
	if (wantCopyTest) {
		wantCopyTest = false;
		if (testPick.of == TestPick::Preset)
			AddTest(TestItems::Presets()[testPick.group].items[testPick.index]);
	}

	if (wantAddTier) {
		wantAddTier = false;
		const int from = list->GetSelected();
		Tier added;
		added.name = IP_NEW_TIER_NAME;
		model.tiers.push_back(added);
		Commit();
		int index = (int)model.tiers.size() - 1;
		Pick(PlaceId(index));
		LoadTier(index);
		BeginCreating(from);
		wantNameFocus = true;
	}

	if (wantAddPart) {
		wantAddPart = false;
		// Off until it is switched on: with no condition yet it would be done to
		// every name there is.
		const int from = list->GetSelected();
		NamePart added;
		added.enabled = false;
		model.nameParts.push_back(added);
		Commit();
		int index = (int)model.nameParts.size() - 1;
		Pick(PlaceId(index));
		LoadPart(index);
		BeginCreating(from);
		wantNameFocus = true;
	}

	if (wantAddGroup) {
		wantAddGroup = false;
		importing = false;
		ItemForge::Group added;
		added.name = IP_NEW_GROUP_NAME;
		model.groups.push_back(added);
		Commit();
		ShowEveryRule();
		int index = (int)model.groups.size() - 1;
		Pick(PlaceId(index));
		LoadGroup(index);
		wantNameFocus = true;
	}

	if (wantAddRule) {
		wantAddRule = false;
		importing = false;
		// Off until it is switched on: a rule with no condition yet matches every
		// item there is.
		ItemForge::Rule added;
		added.enabled = false;
		CreateRule(added, false);
		wantNameFocus = true;
	}

	if (!handedRules.empty()) {
		importing = false;
		ShowView(RulesView);
		for (const ItemForge::Rule& handed : handedRules)
			CreateRule(handed, true);
		handedRules.clear();
	}

	// Only while what was asked about is still the one in hand, which a reload
	// from another client could have changed under the dialog.
	bool confirmed = removeConfirmed && removeKind == editingKind &&
		removeGroup == editingGroup && removeIndex == editingIndex && !Stays(InHandNow());
	removeConfirmed = false;
	if (confirmed) {
		if (editingKind == TierKind) {
			RemoveTier(model, model.tiers[editingIndex].name);
			Commit();
			int next = (std::min)(editingIndex, (int)model.tiers.size() - 1);
			LoadNothing();
			Pick(next >= 0 ? PlaceId(next) : -1);
		} else if (editingKind == PartKind) {
			model.nameParts.erase(model.nameParts.begin() + editingIndex);
			Commit();
			int next = (std::min)(editingIndex, (int)model.nameParts.size() - 1);
			LoadNothing();
			Pick(next >= 0 ? PlaceId(next) : -1);
		} else if (editingKind == TestKind) {
			model.testItems.erase(model.testItems.begin() + editingIndex);
			Commit();
			int next = (std::min)(editingIndex, (int)model.testItems.size() - 1);
			LoadNothing();
			Pick(next >= 0 ? PlaceId(next) : -1);
		} else if (editingKind == GroupKind) {
			const int removed = editingIndex;
			const Held next = Find(list->GetNeighbour(PlaceId(removed)));
			model.groups.erase(model.groups.begin() + removed);
			Commit();
			CloseFoldGap(removed);
			LoadNothing();
			Pick(next.kind != GroupKind ? -1 : PlaceId(next.index - (next.index > removed ? 1 : 0)));
		} else if (editingKind == RuleKind) {
			const int inGroup = editingGroup, removed = editingIndex;
			const Held next = Find(list->GetNeighbour(RuleId(FlatIndex(inGroup, removed))));
			std::vector<ItemForge::Rule>& from = model.groups[inGroup].rules;
			from.erase(from.begin() + removed);
			Commit();
			LoadNothing();
			if (next.kind == RuleKind) {
				Pick(RuleId(FlatIndex(inGroup, next.index - (next.index > removed ? 1 : 0))));
			} else {
				Pick(PlaceId(inGroup));
				list->KeepShown(PlaceId(inGroup));
			}
		}
	}
}

// What goes with the one in hand is said in the question: a group's rules, and
// the rules that take their look from a tier, which keep it as their own.
void ItemPanel::AskToDeleteEditing() {
	if (Stays(InHandNow())) {
		Toasthook::Show(WhyKept(InHandNow()));
		return;
	}
	// One not yet kept is taken out as Discard takes it out, without asking.
	if (creating) {
		CancelCreating();
		return;
	}
	std::string title, question;
	switch (editingKind) {
	case TierKind: {
		const std::string& name = model.tiers[editingIndex].name;
		unsigned int used = RulesUsing(model, name);
		title = "Delete tier";
		question = "Delete " + name + "?";
		if (used > 0)
			question += used == 1 ? " The rule that uses it keeps its look as its own." :
				" The " + std::to_string(used) + " rules that use it keep its look as their own.";
		break;
	}
	case PartKind:
		title = "Delete name part";
		question = "Delete " + PartLabel(model.nameParts[editingIndex]) + "?";
		break;
	case TestKind:
		title = "Delete item";
		question = "Delete " + TestLabel(model.testItems[editingIndex], itemEntries) + "?";
		break;
	case GroupKind: {
		const ItemForge::Group& group = model.groups[editingIndex];
		size_t held = group.rules.size();
		title = "Delete group";
		question = "Delete " + (group.name.empty() ? std::string("this group") : group.name);
		question += held == 0 ? "?" : held == 1 ? " and the rule in it?" :
			" and the " + std::to_string(held) + " rules in it?";
		break;
	}
	case RuleKind: {
		int flat = FlatIndex(editingGroup, editingIndex);
		if (flat < 0)
			return;
		title = "Delete rule";
		question = "Delete " + ruleLabels[flat] + "?";
		break;
	}
	default:
		return;
	}
	removeKind = editingKind;
	removeGroup = editingGroup;
	removeIndex = editingIndex;
	AskToDelete(title, question, [this]() { removeConfirmed = true; });
}

// Which rules are locked by themselves has a column where any is.
void ItemPanel::SetGroupColumns(bool withLocks) {
	std::vector<TableColumn> columns(1, TableColumn("", CHECK_BOX_SIZE).Aligned(Center));
	if (withLocks)
		columns.push_back(TableColumn("", IP_GROUP_LOCK_WIDTH).Aligned(Center));
	columns.push_back(TableColumn("Rule", 80, 4).Wrapping(IP_GROUP_CELL_MOST));
	columns.push_back(TableColumn("Matches", 80, 4, Tokens::Text::Value).Wrapping(IP_GROUP_CELL_MOST));
	columns.push_back(TableColumn(IP_PREVIEW_LABEL, 70, 3));
	columns.push_back(TableColumn("Tier", 30, 1, Tokens::Text::Value));
	groupTable->SetColumns(columns);
}

// Gives the table the rules of the group in hand, again once any of them or what they
// are judged by has changed. Where all that has is which are on only the boxes change,
// so the table stays as it is under a click.
void ItemPanel::ShowGroup() {
	const bool another = groupShownIndex != editingIndex;
	if (!another && groupShownStamp == modelStamp && groupShownItems == itemEntriesFrom)
		return;
	groupShownIndex = editingIndex;
	groupShownStamp = modelStamp;

	const ItemForge::Group& now = model.groups[editingIndex];
	Filter shown;
	shown.tiers = model.tiers;
	shown.nameParts = model.nameParts;
	shown.groups.push_back(now);
	shown.groups[0].name.clear();
	shown.groups[0].enabled = true;
	for (ItemForge::Rule& each : shown.groups[0].rules)
		each.enabled = true;
	if (!another && groupShownItems == itemEntriesFrom && shown == groupShown) {
		for (unsigned int r = 0; r < now.rules.size(); r++)
			groupTable->SetRowTicked((int)r, now.rules[r].enabled);
		groupSaid->SetText(GroupSaid(now, groupUnread));
		return;
	}
	groupShown = shown;
	groupShownItems = itemEntriesFrom;

	Compiled compiled(shown, ItemDisplay::FilterSettings(), &groupReadings);
	std::vector<std::string> problems(now.rules.size());
	for (const Problem& problem : compiled.Problems())
		if (problem.where == Problem::InRule)
			problems[problem.index] = problem.message;

	const bool locks = !now.locked && HoldsLocked(now);
	groupUnread = 0;
	std::vector<TableRow> rows;
	for (unsigned int r = 0; r < now.rules.size(); r++) {
		const ItemForge::Rule& each = now.rules[r];
		const ConditionRows::Rows asked = ConditionRows::Read(each.condition);
		if (problems[r].empty())
			problems[r] = ItemNames::Backwards(asked);
		groupUnread += problems[r].empty() ? 0 : 1;

		TableRow row;
		row.push_back(TableCell().Ticked(each.enabled).Fixed(now.locked || each.locked));
		if (locks)
			row.push_back(each.locked ? TableCell().Marked(Icons::Lock) : TableCell());
		row.push_back(each.name.empty() ? TableCell(IP_NAMELESS).Colored(Tokens::Text::Muted) :
			TableCell(each.name));
		row.push_back(problems[r].empty() ? TableCell(ConditionSaid(each.condition)) :
			TableCell("Matches nothing: " + problems[r]).Colored(Tokens::Text::Danger));
		if (each.hide) {
			row.push_back(TableCell(IP_HIDDEN_TEXT));
			row.push_back(TableCell());
		} else {
			if (problems[r].empty()) {
				const ItemSample::Shown named = ItemSample::Show(compiled, 0, r,
					ItemSample::Sample(asked, LookUpItem));
				row.push_back(TableCell(OnOneLine(named.label)).Colored(named.color));
			} else {
				row.push_back(TableCell());
			}
			row.push_back(each.tier.empty() ? TableCell("None").Colored(Tokens::Text::Muted) :
				TableCell(each.tier));
		}
		rows.push_back(row);
	}
	groupTable->SetRows(std::vector<TableRow>());
	SetGroupColumns(locks);
	groupTable->SetEmptyText(now.locked ? IP_GROUP_EMPTY_LOCKED : IP_GROUP_EMPTY);
	const unsigned int top = another ? 0 : groupTable->GetFirstVisibleRow();
	groupTable->SetRows(rows);
	groupTable->SetScrollTop(top);
	groupSaid->SetText(GroupSaid(now, groupUnread));
}

void ItemPanel::UpdateActions() {
	viewTabs->SetSelected(view);
	importAction->SetPressed(importing);

	if (editingKind == GroupKind)
		ShowGroup();
	if (importing) {
		ShowImportRows();
		ShowImportDetail();
	}
	emptyHint->SetText(EmptyHints[view]);

	// With no name of its own a rule or a name part goes by what it does, which
	// is what the box says in the place of one.
	std::string said;
	if (editingKind == RuleKind && rule.name.empty())
		said = ConditionSaid(rule.condition);
	else if (editingKind == PartKind && part.name.empty())
		said = PartLabel(part);
	else if (editingKind == TestKind && model.testItems[editingIndex].name.empty())
		said = TestLabel(model.testItems[editingIndex], itemEntries);
	if (nameBox->GetPlaceholder() != said)
		nameBox->SetPlaceholder(said);
}

// The item as the game would name it, on an item made up from what the one in
// hand asks for. Worked out again only when the filter has changed.
void ItemPanel::UpdatePreview() {
	if (editingKind == NoKind || editingKind == GroupKind || editingKind == TestKind ||
			previewStamp == modelStamp)
		return;
	previewStamp = modelStamp;

	// A tier is shown as a rule in it that sets nothing of its own, and a name
	// part as a rule that leaves the name as the name parts made it.
	ItemForge::Rule shownRule;
	ConditionRows::Rows shownRows;
	if (editingKind == TierKind) {
		shownRule.tier = model.tiers[editingIndex].name;
		shownRule.sets = 0;
	} else if (editingKind == PartKind) {
		shownRows = ConditionRows::Read(part.condition);
	} else {
		shownRule = rule;
		shownRows = ConditionRows::Read(rule.condition);
	}

	// A name part is shown at work, whether or not the item made up for it is
	// one it would have been done to.
	Filter shownModel;
	shownModel.tiers = model.tiers;
	shownModel.nameParts = model.nameParts;
	if (editingKind == PartKind) {
		shownModel.nameParts[editingIndex].condition.clear();
		shownModel.nameParts[editingIndex].enabled = true;
	}

	ItemSample::Sample sample(shownRows, LookUpItem);
	ItemSample::Shown shown = ItemSample::Show(shownModel, shownRule, sample,
		ItemDisplay::FilterSettings());

	previewLook.color = shownRule.hide ? Tokens::Text::Body : shown.color;
	previewLook.label = shownRule.hide ? std::string(IP_HIDDEN_TEXT) : shown.label;
}

// What a row of the simulator's list is of.
ItemPanel::TestPick ItemPanel::PickedTest(int id) const {
	const int place = id - PlaceId(0), row = id - TestId(0);
	if (place >= 0 && place < (int)model.testItems.size())
		return TestPick(TestPick::Own, 0, (unsigned int)place);
	const std::vector<TestItems::Group>& groups = TestItems::Presets();
	if (row >= IP_TEST_GROUPS && row < IP_TEST_GROUPS + (int)groups.size())
		return TestPick(TestPick::Group, (unsigned int)(row - IP_TEST_GROUPS));
	int index = row - IP_TEST_PRESETS;
	for (unsigned int g = 0; g < groups.size() && index >= 0; g++) {
		if (index < (int)groups[g].items.size())
			return TestPick(TestPick::Preset, g, (unsigned int)index);
		index -= (int)groups[g].items.size();
	}
	return TestPick();
}

// Works out what is made of every item, again only where the rules or what the
// game judges by have changed, or for the player's where one is now another item.
void ItemPanel::JudgeTests() {
	const unsigned int generation = ItemVerdictsGeneration();
	const unsigned int rules = shared->RulesRevision();
	std::vector<std::string> own;
	for (const TestItem& test : model.testItems)
		own.push_back(test.item);
	const bool afresh = presetTraces.empty() || testGeneration != generation ||
		testFilterRevision != rules || testsFrom != ItemAttributeMap.size();
	if (!afresh && own == ownTested)
		return;

	if (afresh) {
		presetTraces.clear();
		for (const TestItems::Group& group : TestItems::Presets()) {
			presetTraces.push_back(std::vector<ItemTrace>());
			for (const TestItem& test : group.items)
				presetTraces.back().push_back(Judged(test.item));
		}
	}
	ownTraces.clear();
	for (const std::string& item : own)
		ownTraces.push_back(Judged(item));

	testGeneration = generation;
	testFilterRevision = rules;
	testsFrom = ItemAttributeMap.size();
	ownTested = own;
	testsRevision++;
}

// Adds an item to the player's, and takes it up with what it is open to change.
void ItemPanel::AddTest(const TestItem& added) {
	testItemFold.SetFolded(false);
	model.testItems.push_back(added);
	Commit();
	int index = (int)model.testItems.size() - 1;
	Pick(PlaceId(index));
	LoadTest(index);
}

// The items shown together, the player's first. One of the player's that is not an
// item yet has nothing to lie on the ground.
void ItemPanel::ShowBoard() {
	std::vector<TestSection> sections;
	std::vector<GroundView::Item> lying;
	unsigned int hidden = 0;
	auto lay = [&](int id, const ItemTrace& trace) {
		if (!trace.judged)
			return;
		lying.push_back(OnTheGround(id, trace));
		hidden += trace.hidden ? 1 : 0;
	};
	if (testPick.of == TestPick::All && !model.testItems.empty()) {
		TestSection own;
		own.title = IP_TEST_OWN;
		for (unsigned int i = 0; i < model.testItems.size(); i++) {
			own.cards.push_back(CardOf(PlaceId((int)i), TestLabel(model.testItems[i], itemEntries),
				ownTraces[i]));
			lay(PlaceId((int)i), ownTraces[i]);
		}
		sections.push_back(own);
	}
	const std::vector<TestItems::Group>& groups = TestItems::Presets();
	for (unsigned int g = 0; g < groups.size(); g++) {
		if (testPick.of == TestPick::Group && testPick.group != g)
			continue;
		TestSection section;
		section.title = groups[g].name;
		for (unsigned int i = 0; i < groups[g].items.size(); i++) {
			section.cards.push_back(CardOf(PresetId(g, i), groups[g].items[i].name,
				presetTraces[g][i]));
			lay(PresetId(g, i), presetTraces[g][i]);
		}
		sections.push_back(section);
	}
	testBoard->Show(sections);
	boardGround->SetItems(lying);

	std::string levels = "Filter level " + std::to_string(Item::GetFilterLevel()) +
		", ping level " + std::to_string(Item::GetPingLevel());
	if (hidden > 0)
		levels += ", " + std::to_string(hidden) + " hidden";
	testLevels->SetText("%s", levels.c_str());
}

// Keeps which items are shown and the row picked saying the same thing, whichever
// of the two was changed: a row is picked only while it is what is shown.
void ItemPanel::FollowSimulator() {
	const int selected = list->GetSelected();
	if (simulatorShow == simulatorShown) {
		if (selected >= 0)
			simulatorShow = ShowPickedRow;
		else if (simulatorShow == ShowPickedRow)
			simulatorShow = ShowAllItems;
	} else if (simulatorShow != ShowPickedRow) {
		if (selected >= 0)
			simulatorPicked = selected;
		Pick(-1);
	} else if (PickedTest(simulatorPicked).of != TestPick::Nothing) {
		Pick(simulatorPicked);
	} else {
		list->SelectFirst();
	}
	simulatorShown = simulatorShow;
}

// What is said of the item shown, or of the items. Worked out again only when
// others are to be shown, or the filter or what the game judges by has changed.
void ItemPanel::UpdateSimulator() {
	JudgeTests();
	const int selected = list->GetSelected();
	testPick = simulatorShow == ShowAllItems ? TestPick(TestPick::All) :
		simulatorShow == ShowPointedAt ? TestPick(TestPick::PointedAt) : PickedTest(selected);
	const bool same = selected == testShown && simulatorShow == testShownAs;
	if (same && testPick.of != TestPick::PointedAt && testShownStamp == modelStamp &&
			testShownRevision == testsRevision)
		return;
	if (!same)
		testPage->ToTop();
	testShown = selected;
	testShownAs = simulatorShow;
	testShownStamp = modelStamp;
	testShownRevision = testsRevision;

	testTrace = ItemTrace();
	for (std::string& said : testSaid)
		said.clear();
	if (testPick.IsMany()) {
		ShowBoard();
		return;
	}

	if (testPick.of == TestPick::Own) {
		testTrace = ownTraces[testPick.index];
	} else if (testPick.of == TestPick::Preset) {
		const TestItem& test = TestItems::Presets()[testPick.group].items[testPick.index];
		testTrace = presetTraces[testPick.group][testPick.index];
		const std::string said = TestSaid(test, itemEntries);
		testSaid[TestWhat] = said == test.name ? said : test.name + " - " + said;
	} else if (testPick.of == TestPick::PointedAt) {
		testTrace = LastItemPointedAt();
		testSaid[TestWhat] = testTrace.item;
	}
	testHint->SetText("%s", testPick.of == TestPick::Own ? IP_TEST_NO_ITEM : IP_TEST_HINT);

	if (testTrace.judged) {
		const ItemForge::Rule* by = NULL;
		if (testTrace.forge && testTrace.group < model.groups.size() &&
				testTrace.rule < model.groups[testTrace.group].rules.size())
			by = &model.groups[testTrace.group].rules[testTrace.rule];
		if (by) {
			testSaid[TestOwner] = "Rule: " + RuleLabel(*by, by->name.empty() ?
				ConditionSaid(by->condition) : std::string());
			testSaid[TestTier] = by->hide ? std::string() : by->tier.empty() ? "None" : by->tier;
			for (unsigned int index : testTrace.nameParts)
				if (index < model.nameParts.size())
					testSaid[TestParts] += (testSaid[TestParts].empty() ? "" : ", ") +
						PartLabel(model.nameParts[index]);
		} else if (testTrace.forge) {
			testSaid[TestOwner] = "A Forge rule";
		} else {
			testSaid[TestOwner] = testTrace.file + (testTrace.lineNumber > 0 ?
				", line " + std::to_string(testTrace.lineNumber) : std::string());
			testSaid[TestTier] = testTrace.line.empty() ? "No line names it" : testTrace.line;
		}
		if (testTrace.hidden)
			testSaid[TestGround] = IP_TEST_HIDDEN;
		if (testTrace.markedFrom > 0 && !testTrace.marker.Draws())
			testSaid[TestMap] = "From ping level " + std::to_string(testTrace.markedFrom) +
				". Yours is " + std::to_string(Item::GetPingLevel()) + ".";
		testGround->SetItems({ OnTheGround(0, testTrace) });
		testGround->SetMarker(testTrace.marker);
	}
	// For an item of the filter source the third line is the line that decided.
	testLabels[TestTier]->SetText("%s",
		testTrace.judged && !testTrace.forge ? "Line" : TestLineLabels[TestTier]);
	for (int i = 0; i < TestLineCount; i++)
		testValues[i]->SetText(testSaid[i]);
}

void ItemPanel::Sync() {
	if (!built)
		BuildControls();

	if (shared->Revision() != seenRevision)
		TakeModel();
	// Saved, it is there like any other.
	if (creating && !BH::itemForge->HasChanges())
		creating = false;
	RefreshRules();
	unsigned int viewBefore = view;
	DoRequests();
	bool switched = view != viewBefore;
	list->SetSearch(view == RulesView ? searchBox->GetText() : std::string());
	list->SetShowing(view == RulesView ? (MarkerListhook::Showing)showing : MarkerListhook::ShowAll);
	if (view == SimulatorView)
		FollowSimulator();

	const int selected = list->GetSelected();
	const Held held = Find(selected);
	// A pick that is of nothing is put on the first row, but not in the frame
	// the list is still showing the part of the filter that was just left.
	bool testing = view == SimulatorView && PickedTest(selected).of != TestPick::Nothing;
	if (held.kind == NoKind && selected >= 0 && !switched && !testing) {
		if (KeepsPick())
			list->SelectFirst();
		else
			Pick(-1);
	}
	// Picking a row is a way out of pasting a line in.
	if (importing && selected != importPicked)
		importing = false;

	if (!IsInHand(held)) {
		switch (held.kind) {
		case TierKind: LoadTier(held.index); break;
		case PartKind: LoadPart(held.index); break;
		case TestKind: LoadTest(held.index); break;
		case GroupKind: LoadGroup(held.index); break;
		case RuleKind: LoadRule(held.group, held.index); break;
		default: LoadNothing(); break;
		}
	}

	if (!importing)
		Collect();
	form->Sync(itemEntries);
	testForm->Sync(itemEntries);
	if (view == SimulatorView)
		UpdateSimulator();
	UpdatePreview();
	UpdateActions();
}

// Judged here as well as where the items are shown, since the list is given its
// rows whatever is in hand.
unsigned int ItemPanel::RowsRevision() {
	RefreshRules();
	if (view == SimulatorView)
		JudgeTests();
	if (view != rowsView || modelStamp != rowsModel || testsRevision != rowsTests ||
			itemEntriesFrom != rowsItems) {
		rowsView = view;
		rowsModel = modelStamp;
		rowsTests = testsRevision;
		rowsItems = itemEntriesFrom;
		rowsRevision++;
	}
	return rowsRevision;
}

void ItemPanel::AppendRows(std::vector<MarkerListRow>& listed) {
	RefreshRules();
	if (view == TiersView) {
		for (unsigned int i = 0; i < model.tiers.size(); i++)
			listed.push_back(MarkerListRow::Marker(PlaceId((int)i), model.tiers[i].name,
				model.tiers[i].look.marker, model.tiers[i].look.label).Movable().Removable()
				.Named(model.tiers[i].name));
		return;
	}
	if (view == SimulatorView) {
		if (!model.testItems.empty())
			listed.push_back(MarkerListRow::Caption(IP_TEST_OWN));
		for (unsigned int i = 0; i < model.testItems.size(); i++)
			listed.push_back(MarkerListRow::Marker(PlaceId((int)i),
				TestLabel(model.testItems[i], itemEntries), ownTraces[i].marker,
				TestSaid(model.testItems[i], itemEntries))
				.Item(!ownTraces[i].judged || ownTraces[i].hidden).Movable().Removable()
				.Named(model.testItems[i].name));
		if (!model.testItems.empty())
			listed.push_back(MarkerListRow::Caption(IP_TEST_OTHERS));
		const std::vector<TestItems::Group>& groups = TestItems::Presets();
		for (unsigned int g = 0; g < groups.size(); g++) {
			listed.push_back(MarkerListRow::Group(TestId(IP_TEST_GROUPS + (int)g), groups[g].name));
			for (unsigned int i = 0; i < groups[g].items.size(); i++)
				listed.push_back(MarkerListRow::Marker(PresetId(g, i), groups[g].items[i].name,
					presetTraces[g][i].marker, TestSaid(groups[g].items[i], itemEntries))
					.Item(presetTraces[g][i].hidden).Under(1));
		}
		return;
	}
	if (view == NamesView) {
		for (unsigned int i = 0; i < model.nameParts.size(); i++)
			listed.push_back(MarkerListRow::Plain(PlaceId((int)i),
				PartLabel(model.nameParts[i]), model.nameParts[i].condition)
				.Switched(model.nameParts[i].enabled).Movable().Removable()
				.Named(model.nameParts[i].name));
		return;
	}

	unsigned int flat = 0;
	for (unsigned int g = 0; g < model.groups.size(); g++) {
		listed.push_back(GroupRow(g));
		for (unsigned int r = 0; r < model.groups[g].rules.size(); r++, flat++)
			listed.push_back(RuleRow(flat));
	}
}

MarkerListRow ItemPanel::GroupRow(unsigned int index) const {
	const ItemForge::Group& each = model.groups[index];
	return MarkerListRow::Group(PlaceId((int)index), GroupLabel(each))
		.Switched(each.enabled).Locked(each.locked).Movable().Removable().Named(each.name);
}

// The row of a rule, by its place among them all.
MarkerListRow ItemPanel::RuleRow(unsigned int flat) const {
	const ItemForge::Group& in = model.groups[ruleAt[flat].first];
	const ItemForge::Rule& each = in.rules[ruleAt[flat].second];
	return MarkerListRow::Marker(RuleId((int)flat), ruleLabels[flat],
		each.hide ? Look().marker : Resolve(model, each).marker)
		.Switched(each.enabled, !in.enabled).Locked(each.locked, in.locked).Under(1)
		.Movable().Removable().Named(each.name);
}

void ItemPanel::MeasureExtra(unsigned int& labelWidth, unsigned int& detailMinWidth,
		unsigned int& detailHeight, unsigned int& listMinHeight) {
	listMinHeight = IP_LIST_MIN_HEIGHT;
	if (!built)
		return;

	labelWidth = (std::max)(labelWidth,
		(std::max)(form->NaturalLabelWidth(), testForm->NaturalLabelWidth()));
	for (const std::pair<Flexhook*, Texthook*>& each : testPageLabels)
		labelWidth = (std::max)(labelWidth, each.second->GetNaturalXSize() + MAP_ICON_LABEL_GAP);
	for (const std::pair<Flexhook*, Texthook*>& each : pageLabels)
		labelWidth = (std::max)(labelWidth, each.second->GetNaturalXSize() + MAP_ICON_LABEL_GAP);
	labelWidth = (std::max)(labelWidth, previewLabel->GetNaturalXSize() + MAP_ICON_LABEL_GAP);

	MapIconhook* editors[] = { tierEditor, ruleEditor, loneEditor };
	unsigned int editorWidth = 0;
	for (MapIconhook* editor : editors)
		labelWidth = (std::max)(labelWidth, editor->GetNaturalLabelWidth());
	for (MapIconhook* editor : editors) {
		editor->SetLabelWidth(labelWidth);
		editorWidth = (std::max)(editorWidth, editor->GetMinXSize());
	}

	// The widest single field: a sound a rule has as its own, with what plays it.
	unsigned int widest = (std::max)((std::max)(lookWidth, changeWidth), (unsigned int)IP_INPUT_MIN);
	unsigned int fieldWidth = labelWidth + ownWidth + widest + IP_OWN_GAP + playAction->GetXSize();
	detailMinWidth = (std::max)(detailMinWidth,
		(std::max)((std::max)(editorWidth, fieldWidth), (std::max)(form->MinWidth(),
			labelWidth + testForm->MinWidth())) + editPage->Gutter());
	if (importShowWidth == 0)
		importShowWidth = importShowChoice->GetXSize();
	detailMinWidth = (std::max)(detailMinWidth, labelWidth + importShowWidth + editPage->Gutter());
	detailMinWidth = (std::max)(detailMinWidth, groupMinWidth);

	// The name, the least of the page and the preview.
	detailHeight = (std::max)(detailHeight, (unsigned int)(MAP_ICON_ROW_HEIGHT + Tokens::Space::XS +
		IP_PAGE_ROWS * MAP_ICON_ROW_HEIGHT + IP_SECTION_GAP) + LookTile::HeightOf(LookTile::Look()));
	detailHeight = (std::max)(detailHeight, (unsigned int)(IP_IMPORT_ROWS * MAP_ICON_ROW_HEIGHT +
		IP_IMPORT_TABLE_MIN + IP_IMPORT_HEAD + IP_IMPORT_PAGE_MIN));
}

// Which of the tab's parts the row picked and the view have a use for.
// Everything else is put away, and the containers close up over it.
void ItemPanel::ShowExtra(int selectedId) {
	if (!built)
		return;

	Buttonhook* adders[] = { addRuleAction, addGroupAction, addTierAction, addPartAction,
		addTestAction };
	const unsigned int adderView[] = { RulesView, RulesView, TiersView, NamesView, SimulatorView };
	for (int i = 0; i < 5; i++)
		adders[i]->SetActive(adderView[i] == view);
	importAction->SetActive(view == RulesView || view == NamesView);
	for (Flexhook* row : { searchRow, showingRow })
		row->SetActive(view == RulesView && !model.groups.empty());
	simulatorRow->SetActive(view == SimulatorView);

	bool testing = view == SimulatorView && !importing;
	bool onTest = testing && editingKind == TestKind;
	bool editing = editingKind != NoKind && !importing && !testing;
	bool onTier = editing && editingKind == TierKind;
	bool onRule = editing && editingKind == RuleKind;
	bool onGroup = editing && editingKind == GroupKind;
	bool onPart = editing && editingKind == PartKind;

	// Only where the list has nothing in it to pick.
	bool empty = view == TiersView ? model.tiers.empty() :
		view == NamesView ? model.nameParts.empty() :
		view == RulesView && model.groups.empty();
	emptyHint->SetActive(empty && !importing);
	importForm->SetActive(importing);
	importLinesRow->SetActive(importSource == FromPaste);
	importFileRow->SetActive(importSource == FromFile);
	importIntoField->SetActive(!importHeaded);
	importCommentedRow->SetActive(importAnyCommented);
	importSummary->SetActive(!importEntries.empty());
	importShowRow->SetActive(!importEntries.empty());
	const bool detailed = importing && PickedImport() >= 0;
	importDetail->SetActive(detailed);
	if (importing)
		SizeImportDetail();

	// A tier is always in use, so only its name is over its page. So is the name
	// of an item of the player's. Over many of the simulator's is how they are shown.
	editForm->SetActive(editing || testing);
	nameRow->SetActive(editing || onTest);
	boardHead->SetActive(testing && testPick.IsMany());
	enabledSlot->SetActive(editing && !onTier);
	lockSlot->SetActive(onRule || onGroup);
	pageRegion->SetActive(!onGroup);
	groupForm->SetActive(onGroup);
	groupSaidRow->SetActive(onGroup && !model.groups[editingIndex].rules.empty());

	const bool locked = (onRule || onGroup) && Locked(InHandNow());
	const bool stays = (onRule || onGroup) && Stays(InHandNow());
	const bool underLocked = onRule && model.groups[editingGroup].locked;
	lockAction->SetLabel(locked ? "Unlock" : "Lock");
	lockAction->SetEnabled(!underLocked);
	nameBox->SetEnabled(!locked);
	enabledToggle->SetEnabled(!stays);
	editPage->SetReadOnly(locked);
	// Greyed like the box, the hint would read as what is in it.
	descriptionBox->SetPlaceholder(locked ? "" : IP_DESCRIPTION_HINT);
	lockedRow->SetActive(stays);
	lockedBanner->SetText(onGroup ? (locked ? IP_GROUP_LOCKED : IP_GROUP_HOLDS) :
		underLocked ? IP_UNDER_LOCKED : IP_RULE_LOCKED);
	offRow->SetActive((onRule && enabled && !model.groups[editingGroup].enabled) ||
		(onGroup && !enabled && !model.groups[editingIndex].rules.empty()));
	offBanner->SetText(onGroup ? IP_GROUP_OFF : IP_UNDER_OFF);
	UpdateLosses();
	lossRow->SetActive(onRule && !lossSaid.empty());
	lossBanner->SetText(lossSaid);
	previewForm->SetActive(onTier || onRule || onPart ||
		(testing && testPick.IsOne() && testTrace.judged));
	previewTile->SetActive(!testing);
	testGround->SetActive(testing);
	const int spare = (int)editForm->GetYSize() - (IP_GROUND_ROWS + 1) * MAP_ICON_ROW_HEIGHT;
	testGround->SetHeight((unsigned int)(std::min)(IP_GROUND_MOST, (std::max)(IP_GROUND_LEAST, spare)));

	// Once its form is shown, since the caret does not stay in a box that is not.
	if (wantNameFocus) {
		wantNameFocus = false;
		Inputhook* box = !importing ? nameBox : importSource == FromPaste ? importBox : NULL;
		if (box) {
			box->SetFocused(true);
			box->SelectAll();
		}
	}

	// The preview's label is in the column the page's are, and its look is
	// what the page shown has made it.
	previewForm->SetRule(previewLabel, Flexhook::Rule::Fixed((int)LabelWidth()));
	if (editing || testing || importing)
		LayOutNow();
	ShowImportPage(detailed);
	ShowPage(editing && !onGroup);
	ShowTestPage(testing);
	previewTile->SetLook(previewLook);
}

// Gives the simulator's page the board, or the rows of the one item shown. Items that
// lie on the ground have it in the page's place.
void ItemPanel::ShowTestPage(bool testing) {
	const bool many = testPick.IsMany(), own = testPick.of == TestPick::Own;
	const bool goes = testTrace.judged && testTrace.forge;
	const bool lying = testing && many && boardAs == OnGround;
	std::string key = std::to_string(testShown) + "/" + std::to_string(testShownAs) + "/" +
		std::to_string(LabelWidth()) + "/";
	if (many) {
		key += testBoard->LayoutKey();
	} else {
		key += (testTrace.judged ? "j" : "-") + std::string(goes ? "g" : "-");
		// The words too, since how many lines they take is how tall a row is.
		for (const std::string& said : testSaid)
			key += "/" + said;
		if (own)
			key += testForm->LayoutKey();
	}

	const unsigned int x = pageRegion->GetX() - tab->GetX(), y = pageRegion->GetY() - tab->GetY();
	boardGround->SetActive(lying);
	if (lying)
		boardGround->Place(x, y, pageRegion->GetXSize(), pageRegion->GetYSize());
	bool given = testPage->Place(testing && !lying, x, y, pageRegion->GetXSize(),
		pageRegion->GetYSize(), key);
	testForm->PlaceOverlays(testing && own);
	if (!given)
		return;

	for (const std::pair<Flexhook*, Texthook*>& each : testPageLabels)
		each.first->SetRule(each.second, Flexhook::Rule::Fixed((int)LabelWidth()));
	if (many) {
		testBoard->AddRows();
		testPage->End();
		return;
	}

	if (own) {
		testPage->BeginPart(testItemSection, &testItemFold);
		testForm->AddRows(LabelWidth());
		testPage->EndPart();
		testPage->AddGap(IP_SECTION_GAP);
	}
	if (!testTrace.judged) {
		testPage->Add(testHintRow);
	} else {
		testPage->BeginPart(testVerdictSection, &testVerdictFold);
		for (int i = 0; i < TestLineCount; i++)
			if (!testSaid[i].empty())
				testPage->Add(testLines[i]);
		const bool copies = testPick.of == TestPick::Preset;
		testGoAction->SetActive(goes);
		testCopyAction->SetActive(copies);
		if (goes || copies)
			testPage->Add(testActionsRow);
		testPage->EndPart();
	}
	testPage->End();
}

// Works out what the rule in hand would hide, for the banner under its name.
void ItemPanel::UpdateLosses() {
	const ItemForge::Group* holder = editingKind == RuleKind && !importing ?
		&model.groups[editingGroup] : NULL;
	if (!holder || !holder->enabled || !holder->rules[editingIndex].enabled ||
			!holder->rules[editingIndex].hide) {
		lossSaid.clear();
		lossGroup = lossRule = -1;
		return;
	}

	const DWORD now = GetTickCount();
	const unsigned int revision = shared->RulesRevision(), generation = ItemVerdictsGeneration();
	const bool another = lossGroup != editingGroup || lossRule != editingIndex;
	if (another)
		lossSaid.clear();
	if (another || lossRevision != revision || lossGeneration != generation) {
		lossGroup = editingGroup;
		lossRule = editingIndex;
		lossRevision = revision;
		lossGeneration = generation;
		lossChangedTick = now;
		lossDue = true;
	}
	if (!lossDue || now - lossChangedTick < IP_LOSS_SETTLE)
		return;
	lossDue = false;
	const HideGuard::Losses losses = LossesOnSaving((unsigned int)editingGroup,
		(unsigned int)editingIndex);
	lossSaid = losses.WorthAsking() ?
		"Hides " + HideGuard::Summary(losses) + " you can see now." : std::string();
}

std::string ItemPanel::NameOfRule(unsigned int group, unsigned int index) {
	const ItemForge::Filter filter = shared->Get();
	if (group >= filter.groups.size() || index >= filter.groups[group].rules.size())
		return std::string();
	const ItemForge::Rule& named = filter.groups[group].rules[index];
	EnsureItemEntries();
	return !named.name.empty() ? named.name : ConditionSaid(named.condition);
}

// Gives the page the rows what is in hand has a use for, in the room the column
// has just been laid out to leave it.
void ItemPanel::ShowPage(bool editing) {
	typedef Flexhook::Rule Rule;
	bool onTier = editing && editingKind == TierKind;
	bool onRule = editing && editingKind == RuleKind;
	bool onPart = editing && editingKind == PartKind;
	bool tiered = onRule && !rule.tier.empty();
	bool hides = onRule && doesIndex == 1;
	bool colours = onPart && changeIndex == Colour;

	// What is on a row comes and goes with what the row is for, whether or
	// not the rows are given again.
	Checkhook* owns[] = { ownLabelCheck, ownPingCheck, ownNotifyCheck, ownTrackingCheck,
		ownSoundCheck };
	for (Checkhook* each : owns)
		each->SetActive(tiered);
	tierField->SetActive(!hides);
	textBox->SetActive(!colours);
	colorBox->SetActive(colours);
	playAction->SetEnabled(soundIndex < soundValues.size() && soundValues[soundIndex] != 0);
	// A tier's controls can always be set; a rule's are greyed where they
	// follow its tier, which CollectRule() sees to.
	if (onTier) {
		labelBox->SetEnabled(true);
		pingBox->SetEnabled(true);
		notifyBox->SetEnabled(true);
		trackedCheck->SetEnabled(true);
		soundBox->SetEnabled(true);
	}

	// The marker's editor is as tall as the rows its style has a use for.
	MapIconhook* editor = onTier ? tierEditor : !onRule || hides ? NULL :
		tiered ? ruleEditor : loneEditor;
	if (editor)
		editor->Refresh();
	// A name part has no marker, and a rule that hides its item draws none.
	if (editing) {
		previewLook.marker = editor ? editor->GetShown() : MapIconStyle();
		if (!editor)
			previewLook.marker.icon = MapIcon::None;
		previewLook.mapped = onTier || onRule;
	}

	const bool nameless = onPart && LosesName(part);
	const bool silent = editor && ShowSilence();
	silentRow->SetActive(silent);
	std::string key = std::to_string((int)editingKind) + (tiered ? "t" : "-") + (hides ? "h" : "-") +
		(silent ? "s" : "-") + (nameless ? "n" : "-") + "/" +
		std::to_string(LabelWidth()) + "/" + std::to_string(lookWidth) + "/" + form->LayoutKey() + "/" +
		std::to_string(editor ? editor->GetBandCount() : 0) + "/" +
		std::to_string(editor ? editor->GetYSize() : 0);
	bool given = editPage->Place(editing, pageRegion->GetX() - tab->GetX(),
		pageRegion->GetY() - tab->GetY(), pageRegion->GetXSize(), pageRegion->GetYSize(), key);
	form->PlaceOverlays(onRule || onPart);
	if (!given)
		return;

	// Every label is given the one column.
	for (const std::pair<Flexhook*, Texthook*>& each : pageLabels)
		each.first->SetRule(each.second, Rule::Fixed((int)LabelWidth()));

	// The marker's editor is laid to the columns the fields are.
	if (editor)
		editor->SetLabelWidth(LabelWidth());
	Columns::Pair columns = fields.Share(editPage->Width(), editor ? editor->GetColumnWidth() : 0);
	if (editor)
		editor->SetSecondColumn((unsigned int)columns.second);

	auto look = [&]() {
		editPage->Add(labelRow);
		editPage->Add(pingNotifyRow);
		editPage->Add(soundTrackerRow);
		editPage->Add(editor);
	};
	auto matches = [&]() {
		editPage->AddGap(IP_SECTION_GAP);
		editPage->BeginPart(matchSection, &matchFold);
		form->AddRows(LabelWidth());
		editPage->EndPart();
	};

	if (onTier) {
		editPage->BeginPart(lookSection, &lookFold);
		look();
		editPage->EndPart();
	} else if (onRule) {
		editPage->BeginPart(lookSection, &lookFold);
		editPage->Add(doesRow);
		if (hides) {
			editPage->Add(hiddenRow);
		} else {
			look();
			editPage->Add(descriptionRow);
		}
		editPage->EndPart();
		matches();
	} else if (onPart) {
		editPage->BeginPart(nameSection, &nameFold);
		editPage->Add(partDoesRow);
		editPage->Add(partWithRow);
		if (nameless)
			editPage->Add(partNamelessRow);
		editPage->Add(partDescriptionRow);
		editPage->EndPart();
		matches();
	}
	editPage->End();
}

// While lines are being imported the keys are for them, and not for the list of what
// is there already, where picking another row would leave the page.
bool ItemPanel::OnKey(bool up, BYTE key) {
	if (!importing || Overlays::AnyTransient() || Inputhook::current || OverlayOpen())
		return MarkerPanel::OnKey(up, key);
	if (key == VK_SPACE)
		return !up && importTable->TickSelected();
	return importTable->SelectKey(up, key);
}

void ItemPanel::OnClose() {
	MarkerPanel::OnClose();
	if (!built)
		return;
	importing = false;
	DropFocus();
}

// Why none of the filter is being used, then what is wrong with the one in hand,
// then how many rules a search and the choice of which to show leave.
std::string ItemPanel::GetStatus() {
	std::string status = MarkerPanel::GetStatus();
	if (!status.empty())
		return status;
	if (!(*BH::MiscToggles2)["Advanced Item Display"].state)
		return "Not used while Item filter is off";
	if (!ItemDisplay::ForgeEnabled())
		return "Not used while Use Forge item rules is off";
	if (importing)
		return std::string();

	if (built && (editingKind == RuleKind || editingKind == PartKind) && !form->Problem().empty())
		return "Matches nothing: " + form->Problem();
	if (built && editingKind == TestKind && !testForm->Problem().empty())
		return "Fits no item: " + testForm->Problem();
	if (built && view == RulesView && (showing != MarkerListhook::ShowAll ||
			!ListTree::Needle(searchBox->GetText()).empty()))
		return std::to_string(list->GetFoundCount()) + " of " +
			std::to_string(ruleAt.size()) + " rules match";
	return std::string();
}
