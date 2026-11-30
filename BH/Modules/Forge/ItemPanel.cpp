#include "ItemPanel.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include "../Item/DropSounds.h"
#include "../Item/ItemDisplay.h"
#include "../Item/ItemForgeImport.h"
#include "../Item/ItemSample.h"
#include "../Settings/SettingsRegistry.h"
#include "../../BH.h"
#include "../../MPQInit.h"
#include "../../StringUtil.h"
#include "../../Drawing/Basic/Texthook/Texthook.h"
#include "../../Drawing/Advanced/Checkhook/Checkhook.h"
#include "../../Drawing/Advanced/Combohook/Combohook.h"
#include "../../Drawing/Advanced/Inputhook/Inputhook.h"
#include "../../Drawing/Advanced/Listhook/Listhook.h"

using namespace Drawing;
using namespace ItemForge;

// The list is held at one width whatever its rows come to be called: a name is
// typed a letter at a time, and a list that widened with it would move the
// editor it is typed in. A longer name is cut short in its row.
#define IP_LIST_WIDTH		196

// The least the list is shown in: seven rows. With more it scrolls.
#define IP_LIST_MIN_HEIGHT	(7 * MM_ROW_HEIGHT)

// Over the list: which part of the filter it shows.
#define IP_HEADER_HEIGHT	MAP_ICON_ROW_HEIGHT
#define IP_VIEW_GAP			10

// Under the list: what adds to it, clear of the last row.
#define IP_FOOTER_GAP		6
#define IP_FOOTER_HEIGHT	(IP_FOOTER_GAP + MM_TEXT_HEIGHT + 2)
#define IP_ADD_INSET		2
#define IP_ADD_GAP			10

#define IP_SECTION_GAP		8
#define IP_ACTION_GAP		14
#define IP_PAGE_GAP			16
#define IP_OWN_GAP			8
#define IP_BOUND_GAP		6
#define IP_INPUT_MIN		150
#define IP_ARROW_ROOM		6
#define IP_COMBO_ROWS		9

// How many items the list under their box shows before it scrolls, how far
// under the box it hangs, clear of the panel it draws itself on, and how much
// taller than its text a row is, so one tick box does not sit against the next.
#define IP_PICKER_ROWS		9
#define IP_PICKER_DROP		5
#define IP_PICKER_PADDING	6

// A bound is a count of sockets or an item's level, neither of which has more
// digits than this.
#define IP_BOUND_DIGITS		2

// The lines the preview takes: what it is of, the label and the description.
#define IP_PREVIEW_LINE		(MM_TEXT_HEIGHT + 4)
#define IP_PREVIEW_HEIGHT	(3 * IP_PREVIEW_LINE)

// The rows each editor takes, its name's among them, and the rows that say what
// something matches.
#define IP_CONDITION_ROWS	7
#define IP_TIER_ROWS		6
#define IP_RULE_MATCH_ROWS	(4 + IP_CONDITION_ROWS)
#define IP_RULE_LOOK_ROWS	8
#define IP_PART_ROWS		(5 + IP_CONDITION_ROWS)

#define IP_LABEL_COLOR		Gold
#define IP_LABEL_HOVER		Tan
#define IP_VALUE_COLOR		Silver

// A rule's row is numbered clear of every group's.
#define IP_RULE_ID_OFFSET	100000

#define IP_NEW_TIER_NAME	"New tier"
#define IP_NEW_GROUP_NAME	"New group"
#define IP_RULES_GROUP		"Rules"

// The rows of a condition's tree shown before it scrolls, and how far each is
// set in for every step down, in spaces.
#define IP_TREE_ROWS		5
#define IP_TREE_HEIGHT		(IP_TREE_ROWS * MM_ROW_HEIGHT)
#define IP_TREE_INDENT		"    "

// The most of a line the tester writes before it cuts it short.
#define IP_TEST_CHARS		38

#define IP_TEST_HINT		"Point at an item in your inventory, stash or a shop."

#define IP_IMPORT_HINT		"Paste one ItemDisplay line and press Enter."

namespace {
	const char* const ViewLabels[] = { "Rules", "Tiers", "Names", "Tester" };

	const char* const TestSourceLabels[] = { "Item last pointed at", "A made-up item" };
	const char* const TestLineLabels[] = { "Item", "Decided by", "Tier", "Name parts",
		"Shown as", "Description" };
	const char* const GroupKindLabels[] = { "All of these", "Any of these" };

	// What a part of the filter with nothing in it says in the editor's place.
	const char* const EmptyHints[] = {
		"No rules yet. Add one, or paste a line from BH.cfg.",
		"No tiers. A rule can still set its whole look itself.",
		"No name parts. An item is called what the game calls it.",
		"",
	};

	const char* const NotifyDefaultLabel = "Item's own colour";
	const char* const NotifyOffLabel = "Not announced";

	// The text colours a notification can be said in, by the game's number.
	const char* const NotifyColorLabels[] = {
		"White", "Red", "Green", "Blue", "Gold", "Gray", "Black", "Tan", "Orange",
		"Yellow", "Dark green", "Purple",
	};
	const int NotifyColorCount = sizeof(NotifyColorLabels) / sizeof(NotifyColorLabels[0]);

	const char* const DoesLabels[] = { "Shows the item", "Hides the item" };

	// What a name part does, in the order of ItemForge::NameChange.
	const char* const ChangeLabels[NameChangeCount] = {
		"Colours the name", "Goes before the name", "Goes after the name",
		"Replaces the name",
	};

	Texthook* FieldLabel(HookGroup* group, const char* text) {
		Texthook* label = new Texthook(group, 0, 0, text);
		label->SetColor(IP_LABEL_COLOR);
		label->SetActive(false);
		return label;
	}

	Texthook* Link(HookGroup* group, const char* text, OnClick clicked, void* self) {
		Texthook* link = new Texthook(group, 0, 0, text);
		link->SetColor(IP_LABEL_COLOR);
		link->SetHoverColor(IP_LABEL_HOVER);
		link->SetLeftCallback(clicked, self);
		link->SetActive(false);
		return link;
	}

	Inputhook* Box(HookGroup* group, unsigned int width, const char* placeholder) {
		Inputhook* box = new Inputhook(group, 0, 0, width, "");
		box->SetCompact(true);
		box->SetPlaceholder(placeholder);
		box->SetColor(IP_VALUE_COLOR);
		box->SetActive(false);
		return box;
	}

	Checkhook* Check(HookGroup* group, bool* value, const char* text) {
		Checkhook* check = new Checkhook(group, 0, 0, value, text);
		check->SetTextColor(IP_LABEL_COLOR);
		check->SetHoverColor(IP_LABEL_HOVER);
		check->SetActive(false);
		return check;
	}

	unsigned int ComboWidth(const std::vector<std::string>& options) {
		unsigned int widest = 0;
		for (const std::string& option : options)
			widest = (std::max)(widest, (unsigned int)Texthook::GetTextSize(option, 0).x);
		return 2 * COMBO_PADDING_X + widest + IP_ARROW_ROOM +
			(unsigned int)Texthook::GetTextSize("v", 0).x;
	}

	Combohook* Combo(HookGroup* group, unsigned int width, unsigned int* index,
			const std::vector<std::string>& options) {
		Combohook* combo = new Combohook(group, 0, 0, width, index, options);
		combo->SetMaxVisible(IP_COMBO_ROWS);
		combo->SetActive(false);
		return combo;
	}

	// A bound as typed: digits, and no more of them than a bound has. Whatever
	// else was typed is taken back out of the box. An empty box is no bound.
	int ReadBound(Inputhook* box) {
		std::string text = box->GetText(), digits;
		for (char c : text)
			if (std::isdigit((unsigned char)c) && digits.size() < IP_BOUND_DIGITS)
				digits += c;
		if (digits != text)
			box->SetText("%s", digits.c_str());
		return digits.empty() ? ConditionRows::NoBound : std::atoi(digits.c_str());
	}

	void WriteBound(Inputhook* box, int bound) {
		if (bound == ConditionRows::NoBound)
			box->Clear();
		else
			box->SetText("%d", bound);
	}

	void FillBox(Inputhook* box, const std::string& text) {
		box->SetText("%s", text.c_str());
		box->SetTextPos(0);
	}

	// Puts text in a box that is not being typed in, where it holds other text.
	void ShowText(Inputhook* box, const std::string& text) {
		if (box->IsFocused() || box->GetText() == text)
			return;
		FillBox(box, text);
	}

	std::string Switched(bool enabled, const std::string& label) {
		return enabled ? label : "(off) " + label;
	}

	// The room a rule's items are given where it is said by what it asks.
	const size_t SaidItems = 28;

	// What a rule goes by in its row where it has no name: what it asks, its
	// items by their names.
	std::string RuleLabel(const ItemForge::Rule& rule,
			const std::vector<ItemNames::Entry>& entries) {
		std::string label = !rule.name.empty() ? rule.name :
			ItemNames::Describe(entries, ConditionRows::Read(rule.condition), SaidItems);
		if (rule.hide)
			label += " - hidden";
		return Switched(rule.enabled, label);
	}

	std::string GroupLabel(const ItemForge::Group& group) {
		return Switched(group.enabled, "[ " + (group.name.empty() ? "Group" : group.name) + " ]");
	}

	// What a name part goes by where it has no name: what it does.
	std::string PartLabel(const NamePart& part) {
		std::string label = part.name;
		if (label.empty()) {
			switch (part.change) {
			case Colour: label = "Colour " + part.text; break;
			case Prefix: label = "Before: " + part.text; break;
			case Suffix: label = "After: " + part.text; break;
			default: label = "Becomes " + part.text; break;
			}
		}
		return Switched(part.enabled, label);
	}

	ItemAttributes* LookUpItem(const std::string& code) {
		std::map<std::string, ItemAttributes*>::iterator found = ItemAttributeMap.find(code);
		return found == ItemAttributeMap.end() ? NULL : found->second;
	}

	std::string Capitalised(std::string text) {
		if (!text.empty())
			text[0] = (char)std::toupper((unsigned char)text[0]);
		return text;
	}

	// One line for a label the game would write on several.
	std::string OneLine(std::string text) {
		size_t at = 0;
		while ((at = text.find('\n', at)) != std::string::npos)
			text.replace(at, 1, "  |  ");
		return text;
	}

	// Text cut to a length, with dots where it was cut.
	std::string Fitted(const std::string& text, size_t most) {
		return text.length() <= most ? text : text.substr(0, most - 3) + "...";
	}

	// A row's number, for a tier, a name part or a group by its place, and for a
	// rule by its place among all the rules.
	int PlaceId(int index) { return 1000 + index; }
	int RuleId(int flat) { return 1000 + IP_RULE_ID_OFFSET + flat; }
}

ItemPanel::ItemPanel(UI* ui, std::string name, Shared* shared) :
		MarkerPanel(ui, name, Settings::Category::Items), shared(shared), seenRevision(0),
		modelStamp(1), built(false), view(RulesView), importing(false), importPicked(-1),
		editingKind(NoKind), editingIndex(-1), editingGroup(-1), page(MatchesPage),
		ownLabel(false), ownPing(false), ownNotify(false), ownTracking(false),
		ownSound(false), soundIndex(0), wantPlay(false), soundWidth(0),
		ruleSetsIcon(false), ruleLine(MapIconOverride::LineUnchanged), pingIndex(0),
		notifyIndex(0), tierIndex(0), doesIndex(0), qualityIndex(0), etherealIndex(0),
		itemEntriesFrom(0), summaryLimit(0), itemPicker(NULL), pickerOpen(false),
		treeRead(true), leafShown(-1), nodeGroupIndex(0),
		changeIndex(Prefix), colorIndex(0), tracked(true), enabled(true), testForge(false),
		testGroup(0), testRule(0), testStamp(0), testGeneration(0), testSource(-1),
		previewStamp(0),
		wantAddTier(false), wantAddRule(false), wantAddGroup(false), wantAddPart(false),
		wantImport(false), wantRemove(false), wantNodeInside(false), wantNodeAfter(false),
		wantNodeNot(false), wantNodeRemove(false), wantGoToRule(false), wantMove(0),
		wantPage(-1), wantView(-1),
		removeAsked(false), labelsStamp(0), labelsFrom(0), pingWidth(0), notifyWidth(0), tierWidth(0),
		doesWidth(0), qualityWidth(0), etherealWidth(0), changeWidth(0), colorWidth(0),
		boundWidth(0), ownWidth(0) {
	static_assert(ExtraIdBase == 1000, "the rows are numbered from where a panel's own start");
	for (int& each : picked)
		each = -1;
	model = shared->Get();
	seenRevision = shared->Revision();
}

// Built as the panel first draws, which is on the thread that can measure text.
void ItemPanel::BuildControls() {
	built = true;

	OnClick viewClicked[ViewCount] = { OnRulesViewClicked, OnTiersViewClicked,
		OnNamesViewClicked, OnTesterViewClicked };
	for (int i = 0; i < ViewCount; i++) {
		viewLinks[i] = Link(tab, ViewLabels[i], viewClicked[i], this);
		viewLinks[i]->SetActive(true);
	}

	nameLabel = FieldLabel(tab, "Name");
	nameBox = Box(tab, IP_INPUT_MIN, "");
	nameBox->SetSelectOnFocus(true);
	usedLabel = FieldLabel(tab, "Used");
	enabledCheck = Check(tab, &enabled, "On");

	// The pages something is edited on: what it matches as rows, the same as a
	// tree, and for a rule how it looks.
	matchesTab = Link(tab, "Matches", OnMatchesClicked, this);
	treeTab = Link(tab, "Tree", OnTreeClicked, this);
	lookTab = Link(tab, "Look", OnLookClicked, this);

	std::vector<std::string> does(DoesLabels, DoesLabels + 2);
	doesLabel = FieldLabel(tab, "Does");
	doesWidth = ComboWidth(does);
	doesBox = Combo(tab, doesWidth, &doesIndex, does);

	itemsLabel = FieldLabel(tab, "Items");
	itemsBox = Box(tab, IP_INPUT_MIN, "Any item");
	// What it shows at rest is what was picked, not something to search for.
	itemsBox->SetClearOnFocus(true);

	std::vector<std::string> qualities, ethereals;
	for (unsigned int i = 0; i < ConditionRows::QualityCount; i++)
		qualities.push_back(ConditionRows::QualityLabel(i));
	for (unsigned int i = 0; i < ConditionRows::EtherealCount; i++)
		ethereals.push_back(ConditionRows::EtherealLabel(i));
	qualityLabel = FieldLabel(tab, "Quality");
	qualityWidth = ComboWidth(qualities);
	qualityBox = Combo(tab, qualityWidth, &qualityIndex, qualities);
	etherealLabel = FieldLabel(tab, "Ethereal");
	etherealWidth = ComboWidth(ethereals);
	etherealBox = Combo(tab, etherealWidth, &etherealIndex, ethereals);

	boundWidth = 2 * INPUT_PADDING_X + 4 + (std::max)(
		(unsigned int)Texthook::GetTextSize("99", 0).x,
		(unsigned int)Texthook::GetTextSize("Any", 0).x);
	socketsLabel = FieldLabel(tab, "Sockets");
	socketsMinBox = Box(tab, boundWidth, "Any");
	socketsTo = FieldLabel(tab, "to");
	socketsTo->SetColor(Grey);
	socketsMaxBox = Box(tab, boundWidth, "Any");
	levelLabel = FieldLabel(tab, "Item level");
	levelMinBox = Box(tab, boundWidth, "Any");
	levelTo = FieldLabel(tab, "to");
	levelTo->SetColor(Grey);
	levelMaxBox = Box(tab, boundWidth, "Any");
	Inputhook* bounds[] = { socketsMinBox, socketsMaxBox, levelMinBox, levelMaxBox };
	for (Inputhook* bound : bounds)
		bound->SetSelectOnFocus(true);

	moreLabel = FieldLabel(tab, "And");
	moreBox = Box(tab, IP_INPUT_MIN, "Anything else, as BH.cfg writes it");
	problemText = FieldLabel(tab, "");
	problemText->SetColor(Red);

	tierLabel = FieldLabel(tab, "Tier");
	std::vector<std::string> none;
	none.push_back("None");
	tierBox = Combo(tab, IP_INPUT_MIN, &tierIndex, none);

	labelLabel = FieldLabel(tab, "Label");
	ownLabelCheck = Check(tab, &ownLabel, "Own");
	labelBox = Box(tab, IP_INPUT_MIN, "%NAME%");
	ownWidth = ownLabelCheck->GetXSize() + IP_OWN_GAP;

	std::vector<std::string> levels;
	for (unsigned int level = 0; level <= MaxPingLevel; level++)
		levels.push_back(std::to_string(level));
	pingLabel = FieldLabel(tab, "Ping level");
	ownPingCheck = Check(tab, &ownPing, "Own");
	pingWidth = ComboWidth(levels);
	pingBox = Combo(tab, pingWidth, &pingIndex, levels);

	std::vector<std::string> notifies;
	notifies.push_back(NotifyDefaultLabel);
	notifies.push_back(NotifyOffLabel);
	for (const char* color : NotifyColorLabels)
		notifies.push_back(color);
	notifyLabel = FieldLabel(tab, "Announced");
	ownNotifyCheck = Check(tab, &ownNotify, "Own");
	notifyWidth = ComboWidth(notifies);
	notifyBox = Combo(tab, notifyWidth, &notifyIndex, notifies);
	FillNotifyOptions(NotifyDefault);

	trackingLabel = FieldLabel(tab, "Tracker");
	ownTrackingCheck = Check(tab, &ownTracking, "Own");
	trackedCheck = Check(tab, &tracked, "Counted as a drop");

	std::vector<std::string> sounds;
	sounds.push_back(DropSounds::Label(0));
	for (const DropSounds::Named& named : DropSounds::Offered())
		sounds.push_back(named.label);
	soundLabel = FieldLabel(tab, "Sound");
	ownSoundCheck = Check(tab, &ownSound, "Own");
	soundWidth = ComboWidth(sounds);
	soundBox = Combo(tab, soundWidth, &soundIndex, sounds);
	playAction = Link(tab, "Play", OnPlayClicked, this);
	FillSoundOptions(0);

	descriptionLabel = FieldLabel(tab, "Description");
	descriptionBox = Box(tab, IP_INPUT_MIN, "Added to the item's properties");

	std::vector<std::string> changes(ChangeLabels, ChangeLabels + NameChangeCount);
	changeLabel = FieldLabel(tab, "Does");
	changeWidth = ComboWidth(changes);
	changeBox = Combo(tab, changeWidth, &changeIndex, changes);
	textLabel = FieldLabel(tab, "With");
	textBox = Box(tab, IP_INPUT_MIN, "");
	colorWidth = ComboWidth(ColorNames());
	colorBox = Combo(tab, colorWidth, &colorIndex, ColorNames());

	std::vector<MapIcon::Icon> icons;
	for (int icon = 0; icon < MapIcon::IconCount; icon++)
		if (icon != MapIcon::Chest)
			icons.push_back((MapIcon::Icon)icon);
	MapIconOptions options(icons, true, true);
	tierEditor = new MapIconhook(tab, 0, 0, &tier.look.marker, options);
	tierEditor->SetActive(false);
	ruleEditor = new MapIconhook(tab, 0, 0, &ruleStyle, options,
		MapIconOverride(&ruleSetsIcon, &ruleLine, &ruleBase));
	ruleEditor->SetActive(false);
	loneEditor = new MapIconhook(tab, 0, 0, &ruleStyle, options);
	loneEditor->SetActive(false);

	rawLabel = FieldLabel(tab, "As text");
	rawBox = Box(tab, IP_INPUT_MIN, "Every item");
	treeList = new MarkerListhook(tab, 0, 0);
	treeList->SetActive(false);
	nodeLabel = FieldLabel(tab, "Picked");
	leafBox = Box(tab, IP_INPUT_MIN, "One condition, as BH.cfg writes it");
	std::vector<std::string> groupKinds(GroupKindLabels, GroupKindLabels + 2);
	nodeGroupBox = Combo(tab, ComboWidth(groupKinds), &nodeGroupIndex, groupKinds);
	nodeInsideAction = Link(tab, "+ Inside", OnNodeInsideClicked, this);
	nodeAfterAction = Link(tab, "+ After", OnNodeAfterClicked, this);
	nodeNotAction = Link(tab, "Not", OnNodeNotClicked, this);
	nodeRemoveAction = Link(tab, "Take out", OnNodeRemoveClicked, this);

	testHint = FieldLabel(tab, IP_TEST_HINT);
	testHint->SetColor(Grey);
	for (int i = 0; i < TestLineCount; i++) {
		testLabels[i] = FieldLabel(tab, TestLineLabels[i]);
		testValues[i] = FieldLabel(tab, "");
		testValues[i]->SetColor(White);
	}
	testGoAction = Link(tab, "Go to the rule", OnGoToRuleClicked, this);

	importHint = FieldLabel(tab, IP_IMPORT_HINT);
	importHint->SetColor(Grey);
	importBox = Box(tab, IP_INPUT_MIN, "ItemDisplay[...]: ...");
	importResult = FieldLabel(tab, "");
	importResult->SetColor(Red);
	importAdvice = FieldLabel(tab, "");
	importAdvice->SetColor(Red);
	emptyHint = FieldLabel(tab, "");
	emptyHint->SetColor(Grey);

	previewLabel = FieldLabel(tab, "In game");
	previewLabel->SetColor(Grey);
	previewText = FieldLabel(tab, "");
	previewText->SetColor(White);
	previewDescription = FieldLabel(tab, "");
	previewDescription->SetColor(White);

	addRuleAction = Link(tab, "+ Rule", OnAddRuleClicked, this);
	addGroupAction = Link(tab, "+ Group", OnAddGroupClicked, this);
	importAction = Link(tab, "+ BH.cfg line", OnImportClicked, this);
	addTierAction = Link(tab, "+ Tier", OnAddTierClicked, this);
	addPartAction = Link(tab, "+ Name part", OnAddPartClicked, this);
	upAction = Link(tab, "Move up", OnUpClicked, this);
	downAction = Link(tab, "Move down", OnDownClicked, this);
	removeAction = Link(tab, "Remove", OnRemoveClicked, this);

	// Last, so it is drawn over everything else in the tab.
	itemPicker = new Listhook(tab, 0, 0, 0, 0);
	std::vector<ListColumn> columns;
	columns.push_back(ListColumn("", CHECK_BOX_SIZE + CHECK_LABEL_GAP, 0, 0, White));
	columns.push_back(ListColumn("", 0, 1, 0, Gold, White));
	itemPicker->SetColumns(columns);
	itemPicker->SetRowPadding(IP_PICKER_PADDING);
	// It hangs over the rest of the editor, so it brings its own panel, and is
	// offered a press ahead of what it covers.
	itemPicker->SetFloating(true);
	itemPicker->SetZOrder(-1);
	itemPicker->SetActive(false);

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
// no name here.
void ItemPanel::FillSoundOptions(unsigned int held) {
	std::vector<std::string> options;
	soundValues.clear();
	options.push_back(DropSounds::Label(0));
	soundValues.push_back(0);
	for (const DropSounds::Named& named : DropSounds::Offered()) {
		options.push_back(named.label);
		soundValues.push_back(named.number);
	}
	std::vector<unsigned int>::iterator found =
		std::find(soundValues.begin(), soundValues.end(), held);
	if (found == soundValues.end()) {
		options.push_back(DropSounds::Label(held));
		soundValues.push_back(held);
		found = soundValues.end() - 1;
	}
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
	tierBox->SetXSize(tierWidth);
}

// The filter as something else left it: a revert, or a reload.
void ItemPanel::TakeModel() {
	model = shared->Get();
	seenRevision = shared->Revision();
	modelStamp++;
	RefreshRules();

	bool there = false;
	switch (editingKind) {
	case TierKind: there = editingIndex < (int)model.tiers.size(); break;
	case PartKind: there = editingIndex < (int)model.nameParts.size(); break;
	case GroupKind: there = editingIndex < (int)model.groups.size(); break;
	case RuleKind:
		there = editingGroup < (int)model.groups.size() &&
			editingIndex < (int)model.groups[editingGroup].rules.size();
		break;
	default: break;
	}
	if (!there) {
		LoadNothing();
		list->SelectFirst();
	} else if (editingKind == TierKind) {
		LoadTier(editingIndex);
	} else if (editingKind == PartKind) {
		LoadPart(editingIndex);
	} else if (editingKind == GroupKind) {
		LoadGroup(editingIndex);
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

void ItemPanel::RefreshRules() {
	EnsureItemEntries();
	if (labelsStamp == modelStamp && labelsFrom == itemEntriesFrom)
		return;
	labelsStamp = modelStamp;
	labelsFrom = itemEntriesFrom;
	ruleAt.clear();
	ruleLabels.clear();
	for (unsigned int g = 0; g < model.groups.size(); g++) {
		for (unsigned int r = 0; r < model.groups[g].rules.size(); r++) {
			ruleAt.push_back({ g, r });
			ruleLabels.push_back(RuleLabel(model.groups[g].rules[r], itemEntries));
		}
	}
}

int ItemPanel::FlatIndex(int inGroup, int index) const {
	for (unsigned int flat = 0; flat < ruleAt.size(); flat++)
		if ((int)ruleAt[flat].first == inGroup && (int)ruleAt[flat].second == index)
			return (int)flat;
	return -1;
}

// The group a new rule goes into: the one in hand, or the one the rule in hand
// is in, or the last, which is made where there is none.
int ItemPanel::TargetGroup() {
	if (editingKind == GroupKind)
		return editingIndex;
	if (editingKind == RuleKind)
		return editingGroup;
	if (model.groups.empty()) {
		ItemForge::Group made;
		made.name = IP_RULES_GROUP;
		model.groups.push_back(made);
	}
	return (int)model.groups.size() - 1;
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

void ItemPanel::DropFocus() {
	Inputhook* boxes[] = { nameBox, labelBox, itemsBox, socketsMinBox, socketsMaxBox,
		levelMinBox, levelMaxBox, moreBox, descriptionBox, textBox, importBox, rawBox,
		leafBox };
	for (Inputhook* box : boxes)
		box->SetFocused(false);
}

void ItemPanel::LoadNothing() {
	DropFocus();
	editingKind = NoKind;
	editingIndex = editingGroup = -1;
	removeAsked = false;
	previewStamp = 0;
	conditionProblem.clear();
	ClosePicker();
	// Whatever is taken up next has its tree read afresh.
	treeCondition = "\n";
}

// Fills the rows that say what something matches from its condition.
void ItemPanel::LoadCondition(const std::string& condition) {
	rows = loadedRows = ConditionRows::Read(condition);
	qualityIndex = rows.quality;
	etherealIndex = rows.ethereal;
	itemWords = ItemNames::Words(rows.items);
	ClosePicker();
	UpdateItemsSummary(true);
	FillBox(moreBox, rows.more);
	WriteBound(socketsMinBox, rows.minSockets);
	WriteBound(socketsMaxBox, rows.maxSockets);
	WriteBound(levelMinBox, rows.minLevel);
	WriteBound(levelMaxBox, rows.maxLevel);
}

void ItemPanel::ReadRows(ConditionRows::Rows& into) {
	into.items = ItemNames::Joined(itemWords);
	into.quality = qualityIndex;
	into.ethereal = etherealIndex;
	into.minSockets = ReadBound(socketsMinBox);
	into.maxSockets = ReadBound(socketsMaxBox);
	into.minLevel = ReadBound(levelMinBox);
	into.maxLevel = ReadBound(levelMaxBox);
	into.more = Trim(moreBox->GetText());
}

// Every item the game has and every kind of item, by name. Listed again when
// the game has more items than it did, which is once its tables are read.
void ItemPanel::EnsureItemEntries() {
	if (!itemEntries.empty() && itemEntriesFrom == ItemAttributeMap.size())
		return;
	itemEntriesFrom = ItemAttributeMap.size();
	std::vector<std::pair<std::string, std::string>> items;
	for (const std::pair<const std::string, ItemAttributes*>& item : ItemAttributeMap)
		if (item.second)
			items.push_back({ item.first, item.second->name });
	itemEntries = ItemNames::Build(items);
	summaryWords.clear();
	summaryLimit = 0;
}

// What the box says of the items picked while it is not being searched in:
// their names, or as many of them as the box has room for and a count of the
// rest.
void ItemPanel::UpdateItemsSummary(bool force) {
	EnsureItemEntries();
	unsigned int limit = itemsBox->GetCharacterLimit();
	if (!force && limit == summaryLimit && itemWords == summaryWords)
		return;
	summaryLimit = limit;
	summaryWords = itemWords;
	itemsSummary = ItemNames::Summary(itemEntries, itemWords, limit);
	if (!pickerOpen)
		FillBox(itemsBox, itemsSummary);
}

void ItemPanel::OpenPicker() {
	pickerOpen = true;
	FillPicker();
}

// Filled from what is typed in the box, so the list narrows as the box does:
// what is already picked, then the kinds of item, then the items. The rows keep
// their places as they are ticked, and are put in order again only when the
// list is next filled.
void ItemPanel::FillPicker() {
	EnsureItemEntries();
	pickerText = itemsBox->GetText();
	std::string needle = ToLower(Trim(pickerText));
	auto picked = [this](const std::string& word) {
		return std::find(itemWords.begin(), itemWords.end(), word) != itemWords.end();
	};

	std::vector<ListRow> listed;
	pickerWords.clear();
	auto heading = [&](const char* text) {
		listed.push_back(ListRow({ text }, true));
		pickerWords.push_back(std::string());
	};
	auto add = [&](const std::string& word, const std::string& name, bool ticked) {
		ListRow row({ "", name });
		row.check = ticked ? 1 : 0;
		listed.push_back(row);
		pickerWords.push_back(word);
	};

	// What is picked, in the order it was picked, whether or not it is anything
	// the game has: a word that names nothing can still be taken back out.
	bool any = false;
	for (const std::string& word : itemWords) {
		std::string name = ItemNames::NameOf(itemEntries, word);
		if (!needle.empty() && ToLower(name + " " + word).find(needle) == std::string::npos)
			continue;
		if (!any)
			heading("Picked");
		any = true;
		add(word, name, true);
	}
	static const char* const Headings[] = { "Kinds of item", "Items" };
	for (int group = 0; group < 2; group++) {
		any = false;
		for (const ItemNames::Entry& entry : itemEntries) {
			if (entry.kind != (group == 0) || picked(entry.word))
				continue;
			if (!needle.empty() && entry.search.find(needle) == std::string::npos)
				continue;
			if (!any)
				heading(Headings[group]);
			any = true;
			add(entry.word, entry.name, false);
		}
	}
	if (listed.empty()) {
		ListRow none({ "", ItemAttributeMap.empty() ? "Reading the game's tables" :
			"No item by that name" });
		none.colors = { Grey, Grey };
		listed.push_back(none);
		pickerWords.push_back(std::string());
	}
	itemPicker->SetRows(listed);
	itemPicker->SetScrollTop(0);
}

void ItemPanel::TogglePick(int row) {
	if (row < 0 || row >= (int)pickerWords.size() || pickerWords[row].empty())
		return;
	const std::string& word = pickerWords[row];
	std::vector<std::string>::iterator held = std::find(itemWords.begin(), itemWords.end(), word);
	bool chosen = held != itemWords.end();
	if (chosen)
		itemWords.erase(held);
	else
		itemWords.push_back(word);
	itemPicker->SetRowCheck(row, !chosen);
}

void ItemPanel::ClosePicker() {
	if (!pickerOpen)
		return;
	pickerOpen = false;
	itemPicker->SetActive(false);
	// Left holding a search, the box would read as though that were what is
	// asked for.
	FillBox(itemsBox, itemsSummary);
}

// A press inside the list takes the caret out of the box, so an unfocused box is
// not by itself a reason to shut the list: the press may be the one ticking an
// item in it. Held while the mouse is on it, and while its scrollbar is being
// dragged, which carries the mouse off it.
bool ItemPanel::PickerHasMouse() {
	if (!itemPicker->IsActive())
		return false;
	if (itemPicker->IsScrolling())
		return true;
	return itemPicker->InRange((unsigned int)Hook::GetMouseX(), (unsigned int)Hook::GetMouseY());
}

void ItemPanel::UpdatePicker() {
	if (!itemsBox->IsActive()) {
		ClosePicker();
		return;
	}
	// A tick arrives on the release, by which time the press has taken the caret
	// out of the box. It is given back, so the next item can be searched for
	// without clicking into the box again.
	int clicked = itemPicker->TakeClickedRow();
	if (clicked >= 0 && pickerOpen) {
		itemPicker->ClearSelection();
		TogglePick(clicked);
		itemsBox->SetFocused(true);
		// What was searched for stays, for ticking another of the same, and is
		// typed over by whatever is searched for next.
		itemsBox->SelectAll();
	} else if (itemsBox->IsFocused()) {
		if (!pickerOpen)
			OpenPicker();
		else if (pickerText != itemsBox->GetText())
			FillPicker();
	} else if (pickerOpen && !PickerHasMouse()) {
		ClosePicker();
	}
	UpdateItemsSummary(false);
}

// Under the box it is filled from, or over it where the screen has no room
// under.
void ItemPanel::PlacePicker() {
	itemPicker->SetActive(pickerOpen && itemsBox->IsActive());
	if (!pickerOpen)
		return;
	unsigned int rowCount = (std::min)((unsigned int)pickerWords.size(),
		(unsigned int)IP_PICKER_ROWS);
	unsigned int height = (std::max)(rowCount, 1u) * itemPicker->GetRowHeight();
	unsigned int below = itemsBox->GetBaseY() + itemsBox->GetYSize() + IP_PICKER_DROP;
	unsigned int screenBelow = itemsBox->GetY() + itemsBox->GetYSize() + IP_PICKER_DROP;
	itemPicker->SetBaseX(itemsBox->GetBaseX());
	if (screenBelow + height + IP_PICKER_DROP > Hook::GetScreenHeight() &&
			itemsBox->GetBaseY() >= height + IP_PICKER_DROP)
		itemPicker->SetBaseY(itemsBox->GetBaseY() - IP_PICKER_DROP - height);
	else
		itemPicker->SetBaseY(below);
	itemPicker->SetSize(itemsBox->GetXSize(), height);
}

// Reads back what the one in hand matches, from whichever page is showing it.
// From the rows the condition is written again only when a row has changed, so
// one that was pasted in is not put in the rows' order just for being looked at.
bool ItemPanel::CollectCondition(std::string& condition) {
	if (page == TreePage)
		return CollectTree(condition);
	ReadRows(rows);
	if (rows == loadedRows)
		return false;
	condition = ConditionRows::Write(rows);
	loadedRows = rows;
	return true;
}

void ItemPanel::PickNode(const ConditionTree::Path& path) {
	treeRows = ConditionTree::Rows(treeRoot);
	for (unsigned int i = 0; i < treeRows.size(); i++)
		if (treeRows[i].path == path)
			treeList->SetSelected((int)i);
	leafShown = -1;
}

// The condition as a tree and as it is written, each of which can be changed.
// A change to the text is read into the tree as the panel next draws.
bool ItemPanel::CollectTree(std::string& condition) {
	typedef ConditionTree::Node Node;
	typedef ConditionTree::Path NodePath;

	// Read again whenever the condition is not the one the tree was last in
	// step with: something else was taken up, or it was changed as text.
	if (condition != treeCondition) {
		treeRead = ConditionTree::ReadForEdit(condition, treeRoot);
		treeCondition = condition;
		PickNode(NodePath());
		ShowText(rawBox, condition);
	}
	std::string before = condition;

	if (rawBox->IsFocused()) {
		std::string typed = Trim(rawBox->GetText());
		if (typed != condition)
			condition = typed;
	} else if (treeRead) {
		int row = treeList->GetSelected();
		if (row < 0 || row >= (int)treeRows.size())
			row = 0;
		NodePath path = treeRows.empty() ? NodePath() : treeRows[row].path;
		Node* node = ConditionTree::At(treeRoot, path);

		// The box under the tree holds the condition picked, and the dropdown
		// what the group picked asks of what is in it.
		if (row != leafShown) {
			leafShown = row;
			leafBox->SetFocused(false);
			FillBox(leafBox, node && node->kind == Node::Leaf ? node->text : std::string());
			nodeGroupIndex = node && node->kind == Node::Or ? 1 : 0;
		}
		if (node && node->kind == Node::Leaf)
			node->text = Trim(leafBox->GetText());
		else if (node && !path.empty() && (node->kind == Node::And || node->kind == Node::Or))
			ConditionTree::SetGroup(treeRoot, path, nodeGroupIndex == 1 ? Node::Or : Node::And);

		// A condition added is there to be written straight away.
		if (wantNodeInside || wantNodeAfter) {
			NodePath added = wantNodeInside ? ConditionTree::AddInside(treeRoot, path, Node(std::string())) :
				ConditionTree::AddAfter(treeRoot, path, Node(std::string()));
			PickNode(added);
			leafShown = treeList->GetSelected();
			FillBox(leafBox, "");
			leafBox->SetFocused(true);
		} else if (wantNodeNot) {
			PickNode(ConditionTree::ToggleNot(treeRoot, path));
		} else if (wantNodeRemove) {
			PickNode(ConditionTree::Remove(treeRoot, path));
		}
		treeRows = ConditionTree::Rows(treeRoot);

		std::string written = ConditionTree::Written(treeRoot);
		if (written != condition) {
			condition = written;
			treeCondition = written;
			ShowText(rawBox, written);
		}
	}
	wantNodeInside = wantNodeAfter = wantNodeNot = wantNodeRemove = false;

	if (condition == before)
		return false;
	// The rows are kept in step, for when their page is turned to.
	LoadCondition(condition);
	return true;
}

// Reads a condition the way the game will, under its group's where it has one,
// to say what is wrong with it where something is.
void ItemPanel::CheckCondition(const std::string& condition,
		const std::string& groupCondition) {
	Filter one;
	ItemForge::Group holder;
	holder.condition = groupCondition;
	ItemForge::Rule asked;
	asked.condition = condition;
	holder.rules.push_back(asked);
	one.groups.push_back(holder);
	Compiled compiled(one, ItemDisplay::FilterSettings());
	conditionProblem = compiled.Problems().empty() ? std::string() :
		compiled.Problems()[0].message;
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
		if (soundIndex >= soundValues.size() || soundValues[soundIndex] != look.sound)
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
	LoadCondition(group.condition);
	CheckCondition("", group.condition);
}

void ItemPanel::LoadPart(int index) {
	LoadNothing();
	editingKind = PartKind;
	editingIndex = index;

	part = model.nameParts[index];
	enabled = part.enabled;
	changeIndex = part.change;
	FillBox(nameBox, part.name);
	FillBox(descriptionBox, part.description);
	FillBox(textBox, part.change == Colour ? std::string() : part.text);
	colorIndex = 0;
	const std::vector<std::string>& colors = ColorNames();
	for (unsigned int i = 0; i < colors.size(); i++)
		if (part.change == Colour && colors[i] == part.text)
			colorIndex = i;
	LoadCondition(part.condition);
	CheckCondition(part.condition, "");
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
	LoadCondition(rule.condition);
	CheckCondition(rule.condition, model.groups[inGroup].condition);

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

void ItemPanel::CollectTier() {
	Filter candidate = model;
	Tier& kept = candidate.tiers[editingIndex];

	// A name another tier has, or no name, is not taken: the tier keeps the one
	// it had, and its box says so once it is left.
	std::string typed = Trim(nameBox->GetText());
	std::string had = kept.name;
	if (!typed.empty() && typed != had)
		RenameTier(candidate, had, typed);
	ShowText(nameBox, candidate.tiers[editingIndex].name);

	kept.look.marker = tier.look.marker;
	kept.look.label = labelBox->GetText();
	kept.look.pingLevel = pingIndex;
	if (notifyIndex < notifyValues.size())
		kept.look.notify = notifyValues[notifyIndex];
	kept.look.noTracking = !tracked;
	if (soundIndex < soundValues.size())
		kept.look.sound = soundValues[soundIndex];

	Normalize(candidate);
	if (candidate != model) {
		model = candidate;
		Commit();
	}
	// The marker is left as the editor holds it, which is what it edits.
	MapIconStyle marker = tier.look.marker;
	tier = model.tiers[editingIndex];
	tier.look.marker = marker;
}

void ItemPanel::CollectGroup() {
	ItemForge::Group kept = model.groups[editingIndex];
	kept.name = Trim(nameBox->GetText());
	kept.enabled = enabled;
	bool asked = CollectCondition(kept.condition);

	Filter candidate = model;
	candidate.groups[editingIndex] = kept;
	Normalize(candidate);
	if (candidate != model) {
		model = candidate;
		Commit();
	}
	group = model.groups[editingIndex];
	group.rules.clear();
	if (asked)
		CheckCondition("", group.condition);
}

void ItemPanel::CollectPart() {
	NamePart kept = model.nameParts[editingIndex];
	kept.name = Trim(nameBox->GetText());
	kept.enabled = enabled;
	kept.description = descriptionBox->GetText();
	bool asked = CollectCondition(kept.condition);

	// A colour is picked from the colours there are; anything else is written.
	// Changing between the two starts what it is written with afresh.
	const std::vector<std::string>& colors = ColorNames();
	if (changeIndex != kept.change && (changeIndex == Colour || kept.change == Colour)) {
		textBox->Clear();
		colorIndex = 0;
	}
	kept.change = changeIndex;
	kept.text = changeIndex == Colour ?
		(colorIndex < colors.size() ? colors[colorIndex] : std::string()) : textBox->GetText();

	Filter candidate = model;
	candidate.nameParts[editingIndex] = kept;
	Normalize(candidate);
	if (candidate != model) {
		model = candidate;
		Commit();
	}
	part = model.nameParts[editingIndex];
	if (asked)
		CheckCondition(part.condition, "");
}

void ItemPanel::CollectRule() {
	ItemForge::Rule kept = model.groups[editingGroup].rules[editingIndex];
	kept.name = Trim(nameBox->GetText());
	kept.enabled = enabled;
	kept.hide = doesIndex == 1;
	kept.description = descriptionBox->GetText();
	bool asked = CollectCondition(kept.condition);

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
				look.marker.borderColor = ruleStyle.borderColor;
				look.marker.borderWidth = ruleStyle.borderWidth;
			}
			if (ruleLine == MapIconOverride::LineOn) {
				sets |= Line;
				look.marker.line = true;
				look.marker.lineColor = ruleStyle.lineColor;
			} else if (ruleLine == MapIconOverride::LineOff) {
				sets |= Line;
				look.marker.line = false;
			}
		}
		kept.sets = tiered ? sets : (unsigned int)AllParts;
		kept.look = look;
	}

	Filter candidate = model;
	candidate.groups[editingGroup].rules[editingIndex] = kept;
	Normalize(candidate);
	if (candidate != model) {
		model = candidate;
		Commit();
	}
	if (retiered) {
		// The controls are filled again from what the rule now is.
		LoadRule(editingGroup, editingIndex);
	} else {
		rule = model.groups[editingGroup].rules[editingIndex];
		if (asked)
			CheckCondition(rule.condition, model.groups[editingGroup].condition);
	}

	// What the rule leaves to its tier follows the tier, and cannot be set.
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

// A pasted line, read as a rule or a name part once Enter is pressed on it.
void ItemPanel::DoImport() {
	if (!importBox->TakeSubmitted())
		return;
	std::string line = Trim(importBox->GetText());
	if (line.empty())
		return;

	Imported imported;
	std::string error;
	if (!ImportLine(line, model, condition_group, imported, &error)) {
		importSaid = error;
		return;
	}
	importSaid.clear();
	importBox->Clear();
	importing = false;

	if (imported.kind == Imported::IsNamePart) {
		model.nameParts.push_back(imported.part);
		Commit();
		ShowView(NamesView);
		int index = (int)model.nameParts.size() - 1;
		Pick(PlaceId(index));
		LoadPart(index);
		return;
	}

	int into = TargetGroup();
	model.groups[into].rules.push_back(imported.rule);
	Commit();
	int index = (int)model.groups[into].rules.size() - 1;
	Pick(RuleId(FlatIndex(into, index)));
	page = MatchesPage;
	LoadRule(into, index);
}

void ItemPanel::DoRequests() {
	if (wantView >= 0) {
		ShowView((unsigned int)wantView);
		wantView = -1;
	}
	if (wantPage >= 0) {
		page = (unsigned int)wantPage;
		wantPage = -1;
		DropFocus();
	}

	// Heard as the game loop next comes round, which is where a sound is made.
	if (wantPlay) {
		wantPlay = false;
		if (soundIndex < soundValues.size())
			ItemDisplay::PlaySoundSoon(soundValues[soundIndex]);
	}

	if (wantGoToRule) {
		wantGoToRule = false;
		int flat = FlatIndex((int)testGroup, (int)testRule);
		if (testForge && flat >= 0) {
			ShowView(RulesView);
			Pick(RuleId(flat));
			page = MatchesPage;
		}
	}

	if (wantImport) {
		wantImport = false;
		DropFocus();
		importing = true;
		importPicked = list->GetSelected();
		importBox->SetFocused(true);
	}
	if (importing)
		DoImport();

	if (wantAddTier) {
		wantAddTier = false;
		Tier added;
		added.name = IP_NEW_TIER_NAME;
		model.tiers.push_back(added);
		Commit();
		int index = (int)model.tiers.size() - 1;
		Pick(PlaceId(index));
		LoadTier(index);
	}

	if (wantAddPart) {
		wantAddPart = false;
		// Off until it is ticked on: with no condition yet it would be done to
		// every name there is.
		NamePart added;
		added.enabled = false;
		model.nameParts.push_back(added);
		Commit();
		int index = (int)model.nameParts.size() - 1;
		Pick(PlaceId(index));
		LoadPart(index);
	}

	if (wantAddGroup) {
		wantAddGroup = false;
		importing = false;
		ItemForge::Group added;
		added.name = IP_NEW_GROUP_NAME;
		model.groups.push_back(added);
		Commit();
		int index = (int)model.groups.size() - 1;
		Pick(PlaceId(index));
		LoadGroup(index);
	}

	if (wantAddRule) {
		wantAddRule = false;
		importing = false;
		int into = TargetGroup();
		// Off until it is ticked on: a rule with no condition yet matches every
		// item there is.
		ItemForge::Rule added;
		added.enabled = false;
		model.groups[into].rules.push_back(added);
		Commit();
		int index = (int)model.groups[into].rules.size() - 1;
		Pick(RuleId(FlatIndex(into, index)));
		page = MatchesPage;
		LoadRule(into, index);
	}

	int move = wantMove;
	wantMove = 0;
	int target = editingIndex + move;
	if (move != 0 && editingKind == TierKind) {
		if (target >= 0 && target < (int)model.tiers.size()) {
			std::swap(model.tiers[editingIndex], model.tiers[target]);
			Commit();
			editingIndex = target;
			Pick(PlaceId(target));
			removeAsked = false;
		}
	} else if (move != 0 && editingKind == PartKind) {
		if (target >= 0 && target < (int)model.nameParts.size()) {
			std::swap(model.nameParts[editingIndex], model.nameParts[target]);
			Commit();
			editingIndex = target;
			Pick(PlaceId(target));
			removeAsked = false;
		}
	} else if (move != 0 && editingKind == GroupKind) {
		if (target >= 0 && target < (int)model.groups.size()) {
			std::swap(model.groups[editingIndex], model.groups[target]);
			Commit();
			editingIndex = target;
			Pick(PlaceId(target));
			removeAsked = false;
		}
	} else if (move != 0 && editingKind == RuleKind) {
		std::vector<ItemForge::Rule>& from = model.groups[editingGroup].rules;
		int toGroup = editingGroup, toIndex = target;
		bool moved = false;
		if (target >= 0 && target < (int)from.size()) {
			std::swap(from[editingIndex], from[target]);
			moved = true;
		} else if ((move < 0 && editingGroup > 0) ||
				(move > 0 && editingGroup + 1 < (int)model.groups.size())) {
			// Past the end of its group, into the one next door at the end it
			// came in by.
			toGroup = editingGroup + move;
			ItemForge::Rule carried = from[editingIndex];
			from.erase(from.begin() + editingIndex);
			std::vector<ItemForge::Rule>& into = model.groups[toGroup].rules;
			into.insert(move < 0 ? into.end() : into.begin(), carried);
			toIndex = move < 0 ? (int)into.size() - 1 : 0;
			moved = true;
		}
		if (moved) {
			Commit();
			editingGroup = toGroup;
			editingIndex = toIndex;
			Pick(RuleId(FlatIndex(toGroup, toIndex)));
			removeAsked = false;
		}
	}

	if (wantRemove) {
		wantRemove = false;
		if (editingKind != NoKind && !removeAsked) {
			removeAsked = true;
		} else if (editingKind == TierKind) {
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
		} else if (editingKind == GroupKind) {
			model.groups.erase(model.groups.begin() + editingIndex);
			Commit();
			int next = (std::min)(editingIndex, (int)model.groups.size() - 1);
			LoadNothing();
			Pick(next >= 0 ? PlaceId(next) : -1);
		} else if (editingKind == RuleKind) {
			int inGroup = editingGroup;
			std::vector<ItemForge::Rule>& from = model.groups[inGroup].rules;
			from.erase(from.begin() + editingIndex);
			Commit();
			// The rule that took its place, or the one before it, or with none
			// left in the group the group itself.
			int next = (std::min)(editingIndex, (int)model.groups[inGroup].rules.size() - 1);
			LoadNothing();
			Pick(next >= 0 ? RuleId(FlatIndex(inGroup, next)) : PlaceId(inGroup));
		}
	}
}

void ItemPanel::UpdateActions() {
	bool up = false, down = false;
	switch (editingKind) {
	case TierKind:
		up = editingIndex > 0;
		down = editingIndex + 1 < (int)model.tiers.size();
		break;
	case PartKind:
		up = editingIndex > 0;
		down = editingIndex + 1 < (int)model.nameParts.size();
		break;
	case GroupKind:
		up = editingIndex > 0;
		down = editingIndex + 1 < (int)model.groups.size();
		break;
	case RuleKind: {
		int flat = FlatIndex(editingGroup, editingIndex);
		up = flat > 0;
		down = flat >= 0 && flat + 1 < (int)ruleAt.size();
		break;
	}
	default:
		break;
	}
	upAction->SetEnabled(up);
	downAction->SetEnabled(down);

	const char* remove = removeAsked ? "Remove?" : "Remove";
	if (removeAction->GetText().compare(remove) != 0) {
		removeAction->SetText("%s", remove);
		removeAction->SetColor(removeAsked ? Red : IP_LABEL_COLOR);
	}

	for (unsigned int i = 0; i < ViewCount; i++)
		viewLinks[i]->SetColor(i == view ? White : IP_LABEL_COLOR);
	// Only a rule has a look, so anything else on that page is on the first.
	if (page == LookPage && editingKind != RuleKind)
		page = MatchesPage;
	matchesTab->SetColor(page == MatchesPage ? White : IP_LABEL_COLOR);
	treeTab->SetColor(page == TreePage ? White : IP_LABEL_COLOR);
	lookTab->SetColor(page == LookPage ? White : IP_LABEL_COLOR);

	// The tree's rows, each set in under what it belongs to.
	std::vector<MarkerListRow> nodes;
	for (unsigned int i = 0; i < treeRows.size(); i++) {
		std::string label;
		for (unsigned int step = 0; step < treeRows[i].depth; step++)
			label += IP_TREE_INDENT;
		label += treeRows[i].kind == ConditionTree::Node::Leaf && treeRows[i].label.empty() ?
			"(write it below)" : treeRows[i].label;
		nodes.push_back(MarkerListRow::Plain((int)i, label));
	}
	treeList->SetRows(nodes);

	if (problemText->GetText() != conditionProblem)
		problemText->SetText("%s", conditionProblem.c_str());
	// What is wrong on one line and what to do about it on the next, which is
	// how the reason is worded: the two either side of a colon.
	size_t colon = importSaid.find(": ");
	std::string wrong = importSaid.substr(0, colon);
	std::string advice = colon == std::string::npos ? std::string() :
		Capitalised(importSaid.substr(colon + 2));
	if (importResult->GetText() != wrong)
		importResult->SetText("%s", wrong.c_str());
	if (importAdvice->GetText() != advice)
		importAdvice->SetText("%s", advice.c_str());
	if (emptyHint->GetText().compare(EmptyHints[view]) != 0)
		emptyHint->SetText("%s", EmptyHints[view]);

	// With no name of its own a rule or a name part goes by what it does, which
	// is what the box says in the place of one.
	std::string said;
	if (editingKind == RuleKind && rule.name.empty())
		said = ItemNames::Describe(itemEntries, ConditionRows::Read(rule.condition), SaidItems);
	else if (editingKind == PartKind && part.name.empty())
		said = PartLabel(part);
	if (nameBox->GetPlaceholder() != said)
		nameBox->SetPlaceholder(said);
}

// The item as the game would name it, on an item made up from what the one in
// hand asks for. Worked out again only when the filter has changed.
void ItemPanel::UpdatePreview() {
	if (editingKind == NoKind || editingKind == GroupKind || previewStamp == modelStamp)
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
		shownRows = rows;
	} else {
		shownRule = rule;
		shownRows = rows;
	}

	// A name part is shown at work, whether or not the item made up for it is
	// one it would have been done to.
	Filter shownModel = model;
	if (editingKind == PartKind) {
		shownModel.nameParts[editingIndex].condition.clear();
		shownModel.nameParts[editingIndex].enabled = true;
	}

	ItemSample::Sample sample(shownRows, LookUpItem);
	ItemSample::Shown shown = ItemSample::Show(shownModel, shownRule, sample,
		ItemDisplay::FilterSettings());

	std::string heading = sample.Known() ? "In game, on " + sample.Name() : "In game";
	previewLabel->SetText("%s", heading.c_str());
	if (shownRule.hide) {
		previewText->SetText("%s", "\377c5Hidden");
		previewDescription->SetText("%s", "");
	} else {
		previewText->SetText("%s", OneLine(shown.label).c_str());
		previewDescription->SetText("%s", OneLine(shown.description).c_str());
	}
}

// What the tester says of the item its list has picked: the one last pointed
// at, or one made up from the rows. Worked out again only when the rows, the
// filter or what the game last judged by have changed.
void ItemPanel::UpdateTester() {
	int source = list->GetSelected() - PlaceId(0);
	if (source < 0 || source >= TestSourceCount)
		source = PointedAt;

	ItemTrace trace;
	if (source == MadeUp) {
		ConditionRows::Rows asked;
		ReadRows(asked);
		asked.more.clear();
		unsigned int generation = ItemVerdictsGeneration();
		if (testSource == MadeUp && asked == testRows && testStamp == modelStamp &&
				testGeneration == generation)
			return;
		testRows = asked;
		testStamp = modelStamp;
		testGeneration = generation;
		ItemSample::Sample sample(asked, LookUpItem);
		trace = TraceSample(sample.Facts(), sample.Context(), sample.Values());
	} else {
		trace = LastItemPointedAt();
	}
	testSource = source;

	for (std::string& said : testSaid)
		said.clear();
	testForge = trace.judged && trace.forge;
	testGroup = trace.group;
	testRule = trace.rule;
	if (trace.judged) {
		testSaid[TestItem] = trace.item;
		testSaid[TestLabel] = trace.hidden ? std::string("\377c5Hidden") : OneLine(trace.label);
		testSaid[TestDescription] = OneLine(trace.description);
		const ItemForge::Rule* by = NULL;
		if (trace.forge && trace.group < model.groups.size() &&
				trace.rule < model.groups[trace.group].rules.size())
			by = &model.groups[trace.group].rules[trace.rule];
		if (by) {
			testSaid[TestOwner] = Fitted("Rule: " + RuleLabel(*by, itemEntries), IP_TEST_CHARS);
			testSaid[TestTier] = by->hide ? std::string() : by->tier.empty() ? "None" : by->tier;
			std::string parts;
			for (unsigned int index : trace.nameParts)
				if (index < model.nameParts.size())
					parts += (parts.empty() ? "" : ", ") + PartLabel(model.nameParts[index]);
			testSaid[TestParts] = Fitted(parts, IP_TEST_CHARS);
		} else if (trace.forge) {
			testSaid[TestOwner] = "A Forge rule";
		} else {
			testSaid[TestOwner] = "The filter source";
			testSaid[TestTier] = Fitted(trace.line.empty() ? "No line names it" : trace.line,
				IP_TEST_CHARS);
		}
	}
	// For an item of the filter source the third line is the line that decided.
	const char* third = trace.judged && !trace.forge ? "Line" : TestLineLabels[TestTier];
	if (testLabels[TestTier]->GetText().compare(third) != 0)
		testLabels[TestTier]->SetText("%s", third);
	for (int i = 0; i < TestLineCount; i++)
		if (testValues[i]->GetText() != testSaid[i])
			testValues[i]->SetText("%s", testSaid[i].c_str());
}

void ItemPanel::Sync() {
	if (!built)
		BuildControls();

	if (shared->Revision() != seenRevision)
		TakeModel();
	RefreshRules();
	unsigned int viewBefore = view;
	DoRequests();
	bool switched = view != viewBefore;

	// What the list says is picked, as something of the model in the part of
	// the filter the list is showing.
	int selected = list->GetSelected();
	Kind kind = NoKind;
	int index = -1, inGroup = -1;
	if (selected >= PlaceId(0)) {
		int place = selected - PlaceId(0);
		if (view == TiersView && place < (int)model.tiers.size()) {
			kind = TierKind;
			index = place;
		} else if (view == NamesView && place < (int)model.nameParts.size()) {
			kind = PartKind;
			index = place;
		} else if (view == RulesView && selected >= RuleId(0)) {
			int flat = selected - RuleId(0);
			if (flat < (int)ruleAt.size()) {
				kind = RuleKind;
				inGroup = (int)ruleAt[flat].first;
				index = (int)ruleAt[flat].second;
			}
		} else if (view == RulesView && place < (int)model.groups.size()) {
			kind = GroupKind;
			index = place;
		}
	}
	// A pick that is of nothing is put on the first row, but not in the frame
	// the list is still showing the part of the filter that was just left.
	bool testing = view == TesterView && selected >= PlaceId(0) &&
		selected < PlaceId(TestSourceCount);
	if (kind == NoKind && selected >= 0 && !switched && !testing)
		list->SelectFirst();
	// Picking a row is a way out of pasting a line in.
	if (importing && selected != importPicked)
		importing = false;

	if (kind != editingKind || index != editingIndex || inGroup != editingGroup) {
		switch (kind) {
		case TierKind: LoadTier(index); break;
		case PartKind: LoadPart(index); break;
		case GroupKind: LoadGroup(index); break;
		case RuleKind: LoadRule(inGroup, index); break;
		default: LoadNothing(); break;
		}
	}

	if (!importing) {
		switch (editingKind) {
		case TierKind: CollectTier(); break;
		case PartKind: CollectPart(); break;
		case GroupKind: CollectGroup(); break;
		case RuleKind: CollectRule(); break;
		default: break;
		}
	}
	UpdatePicker();
	if (view == TesterView)
		UpdateTester();
	UpdatePreview();
	UpdateActions();
}

void ItemPanel::AppendRows(std::vector<MarkerListRow>& listed) {
	RefreshRules();
	MapIconStyle none = Look().marker;

	if (view == TiersView) {
		for (unsigned int i = 0; i < model.tiers.size(); i++)
			listed.push_back(MarkerListRow::Marker(PlaceId((int)i), model.tiers[i].name,
				model.tiers[i].look.marker, model.tiers[i].look.label));
		return;
	}
	if (view == TesterView) {
		for (int i = 0; i < TestSourceCount; i++)
			listed.push_back(MarkerListRow::Plain(PlaceId(i), TestSourceLabels[i]));
		return;
	}
	if (view == NamesView) {
		for (unsigned int i = 0; i < model.nameParts.size(); i++)
			listed.push_back(MarkerListRow::Plain(PlaceId((int)i),
				PartLabel(model.nameParts[i]), model.nameParts[i].condition));
		return;
	}

	unsigned int flat = 0;
	for (unsigned int g = 0; g < model.groups.size(); g++) {
		const ItemForge::Group& each = model.groups[g];
		listed.push_back(MarkerListRow::Plain(PlaceId((int)g), GroupLabel(each),
			each.condition));
		for (unsigned int r = 0; r < each.rules.size(); r++, flat++) {
			const ItemForge::Rule& in = each.rules[r];
			listed.push_back(MarkerListRow::Marker(RuleId((int)flat), ruleLabels[flat],
				in.hide ? none : Resolve(model, in).marker, in.condition));
		}
	}
}

void ItemPanel::MeasureExtra(unsigned int& listWidth, unsigned int& labelWidth,
		unsigned int& detailMinWidth, unsigned int& detailHeight,
		unsigned int& listMinHeight) {
	listWidth = IP_LIST_WIDTH;
	listMinHeight = IP_LIST_MIN_HEIGHT;
	if (!built)
		return;

	Texthook* labels[] = { nameLabel, usedLabel, labelLabel, pingLabel, notifyLabel,
		trackingLabel, soundLabel, doesLabel, itemsLabel, qualityLabel, etherealLabel, socketsLabel,
		levelLabel, moreLabel, tierLabel, descriptionLabel, changeLabel, textLabel };
	for (Texthook* label : labels)
		labelWidth = (std::max)(labelWidth, label->GetXSize() + MAP_ICON_LABEL_GAP);

	MapIconhook* editors[] = { tierEditor, ruleEditor, loneEditor };
	unsigned int editorWidth = 0, editorHeight = 0;
	for (MapIconhook* editor : editors)
		labelWidth = (std::max)(labelWidth, editor->GetNaturalLabelWidth());
	for (MapIconhook* editor : editors) {
		editor->SetLabelWidth(labelWidth);
		editorWidth = (std::max)(editorWidth, editor->GetMinXSize());
		editorHeight = (std::max)(editorHeight, editor->GetYSize());
	}

	unsigned int widest = (std::max)((std::max)(notifyWidth, tierWidth),
		(std::max)(doesWidth + IP_OWN_GAP + enabledCheck->GetXSize(),
			(std::max)(changeWidth, (unsigned int)IP_INPUT_MIN)));
	detailMinWidth = (std::max)(detailMinWidth,
		(std::max)(editorWidth, labelWidth + ownWidth + widest));

	// The tallest of the editors, then the preview and what acts on the one in
	// hand.
	unsigned int tierHeight = IP_TIER_ROWS * MAP_ICON_ROW_HEIGHT + IP_SECTION_GAP +
		editorHeight;
	unsigned int lookHeight = IP_RULE_LOOK_ROWS * MAP_ICON_ROW_HEIGHT + IP_SECTION_GAP +
		editorHeight;
	unsigned int rowsHeight = (std::max)(IP_RULE_MATCH_ROWS, IP_PART_ROWS) *
		MAP_ICON_ROW_HEIGHT;
	// A name part's rows over its tree: its name, whether it is used, what it
	// does, with what and its description, the pages, the condition as text,
	// the tree, the node picked, what acts on it and what is wrong.
	rowsHeight = (std::max)(rowsHeight,
		(unsigned int)(10 * MAP_ICON_ROW_HEIGHT + IP_TREE_HEIGHT));
	detailHeight = (std::max)(detailHeight,
		(std::max)(rowsHeight, (std::max)(tierHeight, lookHeight)) + IP_SECTION_GAP +
		IP_PREVIEW_HEIGHT + IP_SECTION_GAP + MM_TEXT_HEIGHT);
}

unsigned int ItemPanel::ListHeaderHeight() {
	return IP_HEADER_HEIGHT;
}

unsigned int ItemPanel::ListFooterHeight() {
	return IP_FOOTER_HEIGHT;
}

void ItemPanel::LayoutExtra(int selectedId, unsigned int listX, unsigned int listWidth,
		unsigned int footerY, unsigned int detailX, unsigned int detailY,
		unsigned int detailWidth, unsigned int labelWidth) {
	if (!built)
		return;
	PlacePicker();

	// Over the list, which part of the filter it shows; under it, what adds to
	// that part.
	unsigned int x = listX + IP_ADD_INSET;
	for (Texthook* link : viewLinks) {
		link->SetBaseX(x);
		link->SetBaseY(MapIconhook::RowY(detailY, link));
		x += link->GetXSize() + IP_VIEW_GAP;
	}
	Texthook* adders[] = { addRuleAction, addGroupAction, importAction, addTierAction,
		addPartAction };
	const unsigned int adderView[] = { RulesView, RulesView, RulesView, TiersView, NamesView };
	x = listX + IP_ADD_INSET;
	for (int i = 0; i < 5; i++) {
		bool shown = adderView[i] == view;
		adders[i]->SetActive(shown);
		if (!shown)
			continue;
		adders[i]->SetBaseX(x);
		adders[i]->SetBaseY(footerY + IP_FOOTER_GAP);
		x += adders[i]->GetXSize() + IP_ADD_GAP;
	}

	bool editing = editingKind != NoKind && !importing;
	bool onTier = editing && editingKind == TierKind;
	bool onRule = editing && editingKind == RuleKind;
	bool onGroup = editing && editingKind == GroupKind;
	bool onPart = editing && editingKind == PartKind;
	bool paged = onRule || onGroup || onPart;
	bool tree = paged && page == TreePage;
	bool rulesLook = onRule && page == LookPage;
	bool look = onTier || rulesLook;
	bool tiered = onRule && !rule.tier.empty();
	bool testing = view == TesterView && !importing;
	bool madeUp = testing && testSource == MadeUp;
	bool asks = (paged && page == MatchesPage) || madeUp;
	bool matches = onRule && page != LookPage;
	bool colours = onPart && changeIndex == Colour;
	bool previewed = onTier || onRule || onPart;

	Hook* named[] = { nameLabel, nameBox, upAction, downAction, removeAction };
	for (Hook* control : named)
		control->SetActive(editing);
	Hook* previews[] = { previewLabel, previewText, previewDescription };
	for (Hook* control : previews)
		control->SetActive(previewed);
	matchesTab->SetActive(paged);
	treeTab->SetActive(paged);
	lookTab->SetActive(onRule);
	doesLabel->SetActive(matches);
	doesBox->SetActive(matches);
	usedLabel->SetActive(onGroup || onPart);
	enabledCheck->SetActive(matches || onGroup || onPart);
	Hook* asking[] = { itemsLabel, itemsBox, qualityLabel, qualityBox, etherealLabel,
		etherealBox, socketsLabel, socketsMinBox, socketsTo, socketsMaxBox, levelLabel,
		levelMinBox, levelTo, levelMaxBox, moreLabel, moreBox, problemText };
	for (Hook* control : asking)
		control->SetActive(asks);
	// A made-up item is described by the rows alone.
	if (madeUp) {
		moreLabel->SetActive(false);
		moreBox->SetActive(false);
		problemText->SetActive(false);
	}
	Hook* treeControls[] = { rawLabel, rawBox, treeList, nodeLabel, nodeInsideAction,
		nodeAfterAction, nodeNotAction, nodeRemoveAction };
	for (Hook* control : treeControls)
		control->SetActive(tree);
	problemText->SetActive(problemText->IsActive() || tree);
	int nodeRow = treeList->GetSelected();
	ConditionTree::Node::Kind nodeKind = nodeRow >= 0 && nodeRow < (int)treeRows.size() ?
		treeRows[nodeRow].kind : ConditionTree::Node::And;
	bool onTop = nodeRow <= 0;
	leafBox->SetActive(tree && nodeKind == ConditionTree::Node::Leaf);
	nodeGroupBox->SetActive(tree && !onTop && (nodeKind == ConditionTree::Node::And ||
		nodeKind == ConditionTree::Node::Or));
	nodeNotAction->SetEnabled(!onTop);
	nodeRemoveAction->SetEnabled(!onTop);

	testHint->SetActive(testing && testSource == PointedAt && testSaid[TestItem].empty());
	bool tested = testing && !testSaid[TestItem].empty();
	for (int i = 0; i < TestLineCount; i++) {
		bool said = tested && !testSaid[i].empty();
		testLabels[i]->SetActive(said);
		testValues[i]->SetActive(said);
	}
	testGoAction->SetActive(tested && testForge);
	Hook* lookControls[] = { labelLabel, labelBox, pingLabel, pingBox, notifyLabel, notifyBox,
		trackingLabel, trackedCheck, soundLabel, soundBox, playAction };
	for (Hook* control : lookControls)
		control->SetActive(look);
	Hook* ownControls[] = { ownLabelCheck, ownPingCheck, ownNotifyCheck, ownTrackingCheck,
		ownSoundCheck };
	for (Hook* control : ownControls)
		control->SetActive(look && tiered);
	tierLabel->SetActive(rulesLook);
	tierBox->SetActive(rulesLook);
	// A rule's description is with what it matches: the look's page has no room.
	bool described = (onRule && page == MatchesPage) || onPart;
	descriptionLabel->SetActive(described);
	descriptionBox->SetActive(described);
	playAction->SetEnabled(soundIndex < soundValues.size() && soundValues[soundIndex] != 0);
	changeLabel->SetActive(onPart);
	changeBox->SetActive(onPart);
	textLabel->SetActive(onPart);
	textBox->SetActive(onPart && !colours);
	colorBox->SetActive(colours);
	tierEditor->SetActive(onTier);
	ruleEditor->SetActive(rulesLook && tiered);
	loneEditor->SetActive(rulesLook && !tiered);
	importHint->SetActive(importing);
	importBox->SetActive(importing);
	importResult->SetActive(importing);
	importAdvice->SetActive(importing);
	// Only where the list has nothing in it to pick.
	bool empty = view == TiersView ? model.tiers.empty() :
		view == NamesView ? model.nameParts.empty() :
		view == RulesView && model.groups.empty();
	emptyHint->SetActive(empty && !importing);
	emptyHint->SetBaseX(detailX);
	emptyHint->SetBaseY(MapIconhook::RowY(detailY, emptyHint));

	unsigned int controlX = detailX + labelWidth;
	unsigned int controlWidth = detailWidth > labelWidth ? detailWidth - labelWidth : 0;
	unsigned int y = detailY;

	if (importing) {
		importHint->SetBaseX(detailX);
		importHint->SetBaseY(MapIconhook::RowY(y, importHint));
		y += MAP_ICON_ROW_HEIGHT;
		importBox->SetBaseX(detailX);
		importBox->SetBaseY(MapIconhook::RowY(y, importBox));
		importBox->SetXSize(detailWidth);
		y += MAP_ICON_ROW_HEIGHT;
		importResult->SetBaseX(detailX);
		importResult->SetBaseY(MapIconhook::RowY(y, importResult));
		y += MAP_ICON_ROW_HEIGHT;
		importAdvice->SetBaseX(detailX);
		importAdvice->SetBaseY(MapIconhook::RowY(y, importAdvice));
		return;
	}
	// A label in its column and what it names beside it, on one row.
	auto place = [&](Texthook* label, Hook* control, unsigned int at) {
		label->SetBaseX(detailX);
		label->SetBaseY(MapIconhook::RowY(y, label));
		control->SetBaseX(at);
		control->SetBaseY(MapIconhook::RowY(y, control));
		y += MAP_ICON_ROW_HEIGHT;
	};
	auto placeBox = [&](Texthook* label, Inputhook* box) {
		box->SetXSize(controlWidth);
		place(label, box, controlX);
	};
	auto placeBounds = [&](Texthook* label, Inputhook* min, Texthook* to, Inputhook* max) {
		to->SetBaseX(controlX + min->GetXSize() + IP_BOUND_GAP);
		to->SetBaseY(MapIconhook::RowY(y, to));
		max->SetBaseX(to->GetBaseX() + to->GetXSize() + IP_BOUND_GAP);
		max->SetBaseY(MapIconhook::RowY(y, max));
		place(label, min, controlX);
	};

	// The tester: what to point at or the rows a made-up item is described by,
	// then what was decided about it, a line for each thing there is to say.
	if (testing) {
		if (madeUp) {
			placeBox(itemsLabel, itemsBox);
			place(qualityLabel, qualityBox, controlX);
			place(etherealLabel, etherealBox, controlX);
			placeBounds(socketsLabel, socketsMinBox, socketsTo, socketsMaxBox);
			placeBounds(levelLabel, levelMinBox, levelTo, levelMaxBox);
			y += IP_SECTION_GAP;
		}
		testHint->SetBaseX(detailX);
		testHint->SetBaseY(MapIconhook::RowY(y, testHint));
		for (int i = 0; i < TestLineCount; i++) {
			if (!testLabels[i]->IsActive())
				continue;
			place(testLabels[i], testValues[i], controlX);
		}
		testGoAction->SetBaseX(controlX);
		testGoAction->SetBaseY(MapIconhook::RowY(y, testGoAction));
		return;
	}
	if (!editing)
		return;

	// A tier's controls can always be set; a rule's are greyed where they
	// follow its tier, which CollectRule() sees to.
	if (onTier) {
		labelBox->SetEnabled(true);
		pingBox->SetEnabled(true);
		notifyBox->SetEnabled(true);
		trackedCheck->SetEnabled(true);
		soundBox->SetEnabled(true);
	}

	// The same for a row of the look, which a rule in a tier starts with the
	// tick that makes the row its own.
	unsigned int lookX = controlX + (tiered ? ownWidth : 0);
	unsigned int lookWidth = controlWidth > (tiered ? ownWidth : 0) ?
		controlWidth - (tiered ? ownWidth : 0) : 0;
	auto placeLook = [&](Texthook* label, Checkhook* own, Hook* control) {
		own->SetBaseX(controlX);
		own->SetBaseY(MapIconhook::RowY(y, own));
		place(label, control, lookX);
	};
	placeBox(nameLabel, nameBox);

	// What is the same on every page comes ahead of the pages, so they do not
	// move as they are turned.
	if (onGroup || onPart)
		place(usedLabel, enabledCheck, controlX);
	if (onPart) {
		place(changeLabel, changeBox, controlX);
		if (colours) {
			place(textLabel, colorBox, controlX);
		} else {
			placeBox(textLabel, textBox);
		}
		placeBox(descriptionLabel, descriptionBox);
	}

	// The pages, over whatever of the one in hand they turn between.
	if (paged) {
		Texthook* pages[] = { matchesTab, treeTab, lookTab };
		unsigned int at = controlX;
		for (Texthook* each : pages) {
			if (!each->IsActive())
				continue;
			each->SetBaseX(at);
			each->SetBaseY(MapIconhook::RowY(y, each));
			at += each->GetXSize() + IP_PAGE_GAP;
		}
		y += MAP_ICON_ROW_HEIGHT;
	}

	if (matches) {
		enabledCheck->SetBaseX(controlX + doesBox->GetXSize() + IP_OWN_GAP);
		enabledCheck->SetBaseY(MapIconhook::RowY(y, enabledCheck));
		place(doesLabel, doesBox, controlX);
	}

	if (tree) {
		placeBox(rawLabel, rawBox);
		treeList->SetBaseX(detailX);
		treeList->SetBaseY(y);
		treeList->SetSize(detailWidth, IP_TREE_HEIGHT);
		y += IP_TREE_HEIGHT;

		nodeLabel->SetBaseX(detailX);
		nodeLabel->SetBaseY(MapIconhook::RowY(y, nodeLabel));
		leafBox->SetBaseX(controlX);
		leafBox->SetBaseY(MapIconhook::RowY(y, leafBox));
		leafBox->SetXSize(controlWidth);
		nodeGroupBox->SetBaseX(controlX);
		nodeGroupBox->SetBaseY(MapIconhook::RowY(y, nodeGroupBox));
		y += MAP_ICON_ROW_HEIGHT;

		unsigned int at = controlX;
		Texthook* nodeActions[] = { nodeInsideAction, nodeAfterAction, nodeNotAction,
			nodeRemoveAction };
		for (Texthook* each : nodeActions) {
			each->SetBaseX(at);
			each->SetBaseY(MapIconhook::RowY(y, each));
			at += each->GetXSize() + IP_ACTION_GAP;
		}
		y += MAP_ICON_ROW_HEIGHT;
		problemText->SetBaseX(controlX);
		problemText->SetBaseY(MapIconhook::RowY(y, problemText));
		y += MAP_ICON_ROW_HEIGHT;
	}

	if (asks) {
		placeBox(itemsLabel, itemsBox);
		place(qualityLabel, qualityBox, controlX);
		place(etherealLabel, etherealBox, controlX);
		placeBounds(socketsLabel, socketsMinBox, socketsTo, socketsMaxBox);
		placeBounds(levelLabel, levelMinBox, levelTo, levelMaxBox);
		placeBox(moreLabel, moreBox);
		problemText->SetBaseX(controlX);
		problemText->SetBaseY(MapIconhook::RowY(y, problemText));
		y += MAP_ICON_ROW_HEIGHT;
		if (onRule)
			placeBox(descriptionLabel, descriptionBox);
	}

	if (look) {
		if (onRule)
			place(tierLabel, tierBox, controlX);
		labelBox->SetXSize(lookWidth);
		placeLook(labelLabel, ownLabelCheck, labelBox);
		placeLook(pingLabel, ownPingCheck, pingBox);
		placeLook(notifyLabel, ownNotifyCheck, notifyBox);
		placeLook(trackingLabel, ownTrackingCheck, trackedCheck);
		playAction->SetBaseX(lookX + soundBox->GetXSize() + IP_OWN_GAP);
		playAction->SetBaseY(MapIconhook::RowY(y, playAction));
		placeLook(soundLabel, ownSoundCheck, soundBox);
		y += IP_SECTION_GAP;

		MapIconhook* editor = onTier ? tierEditor : tiered ? ruleEditor : loneEditor;
		editor->SetBaseX(detailX);
		editor->SetBaseY(y);
		editor->SetLabelWidth(labelWidth);
		editor->SetXSize(detailWidth);
		y += editor->GetYSize();
	}

	// Over what acts on the one in hand, whichever page is showing, so it does
	// not move as the pages are turned.
	unsigned int previewY = footerY > IP_PREVIEW_HEIGHT ? footerY - IP_PREVIEW_HEIGHT : 0;
	previewY = (std::max)(previewY, y + IP_SECTION_GAP);
	Texthook* lines[] = { previewLabel, previewText, previewDescription };
	for (Texthook* line : lines) {
		line->SetBaseX(detailX);
		line->SetBaseY(previewY);
		previewY += IP_PREVIEW_LINE;
	}

	// On the line of what adds to the list, so what acts on the list reads as
	// one row across the tab.
	x = detailX;
	Texthook* actions[] = { upAction, downAction, removeAction };
	for (Texthook* action : actions) {
		action->SetBaseX(x);
		action->SetBaseY(footerY + IP_FOOTER_GAP);
		x += action->GetXSize() + IP_ACTION_GAP;
	}
}

void ItemPanel::OnClose() {
	MarkerPanel::OnClose();
	if (!built)
		return;
	removeAsked = false;
	importing = false;
	ClosePicker();
	DropFocus();
}

// What stops the filter being saved first, then why none of it is being used,
// then what is in the way of the one in hand.
std::string ItemPanel::GetStatus() {
	std::string status = MarkerPanel::GetStatus();
	if (!status.empty())
		return status;
	if (!(*BH::MiscToggles2)["Advanced Item Display"].state)
		return "Not used while Advanced item display is off";
	if (!ItemDisplay::ForgeEnabled())
		return "Not used while Use Forge item rules is off";
	if (importing)
		return std::string();

	if (removeAsked && editingKind == TierKind) {
		unsigned int used = RulesUsing(model, model.tiers[editingIndex].name);
		if (used > 0)
			return std::to_string(used) + (used == 1 ? " rule keeps" : " rules keep") +
				" its look";
	}
	if (removeAsked && editingKind == GroupKind) {
		size_t held = model.groups[editingIndex].rules.size();
		if (held > 0)
			return std::to_string(held) + (held == 1 ? " rule goes" : " rules go") + " with it";
	}
	if (!conditionProblem.empty() && editingKind != NoKind && editingKind != TierKind)
		return "Matches nothing: " + conditionProblem;
	if (editingKind == RuleKind && !rule.enabled)
		return "Off: tick On once it asks what you want";
	// A sound that will not be heard, said to whoever has just picked one.
	bool sounds = (editingKind == TierKind && tier.look.sound != 0) ||
		(editingKind == RuleKind && page == LookPage && Resolve(model, rule).sound != 0);
	if (sounds && !ItemDisplay::DropSoundsEnabled())
		return "Silent while Drop sounds is off, on the Filter tab";
	if (editingKind == RuleKind && !model.groups[editingGroup].enabled)
		return "Not used while its group is off";
	if (editingKind == PartKind && !part.enabled)
		return "Off: tick On once it asks what you want";
	return std::string();
}

bool ItemPanel::OnAddTierClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantAddTier = true;
	return true;
}

bool ItemPanel::OnAddRuleClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantAddRule = true;
	return true;
}

bool ItemPanel::OnAddGroupClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantAddGroup = true;
	return true;
}

bool ItemPanel::OnAddPartClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantAddPart = true;
	return true;
}

bool ItemPanel::OnImportClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantImport = true;
	return true;
}

bool ItemPanel::OnUpClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantMove = -1;
	return true;
}

bool ItemPanel::OnDownClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantMove = 1;
	return true;
}

bool ItemPanel::OnRemoveClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantRemove = true;
	return true;
}

bool ItemPanel::OnMatchesClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantPage = MatchesPage;
	return true;
}

bool ItemPanel::OnTreeClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantPage = TreePage;
	return true;
}

bool ItemPanel::OnNodeInsideClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantNodeInside = true;
	return true;
}

bool ItemPanel::OnNodeAfterClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantNodeAfter = true;
	return true;
}

bool ItemPanel::OnNodeNotClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantNodeNot = true;
	return true;
}

bool ItemPanel::OnNodeRemoveClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantNodeRemove = true;
	return true;
}

bool ItemPanel::OnTesterViewClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantView = TesterView;
	return true;
}

bool ItemPanel::OnGoToRuleClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantGoToRule = true;
	return true;
}

bool ItemPanel::OnPlayClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantPlay = true;
	return true;
}

bool ItemPanel::OnLookClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantPage = LookPage;
	return true;
}

bool ItemPanel::OnRulesViewClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantView = RulesView;
	return true;
}

bool ItemPanel::OnTiersViewClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantView = TiersView;
	return true;
}

bool ItemPanel::OnNamesViewClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantView = NamesView;
	return true;
}
