#include "ItemPanel.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include "../Item/ItemDisplay.h"
#include "../Item/ItemSample.h"
#include "../Settings/SettingsRegistry.h"
#include "../../BH.h"
#include "../../MPQInit.h"
#include "../../StringUtil.h"
#include "../../Drawing/Basic/Texthook/Texthook.h"
#include "../../Drawing/Advanced/Checkhook/Checkhook.h"
#include "../../Drawing/Advanced/Combohook/Combohook.h"
#include "../../Drawing/Advanced/Inputhook/Inputhook.h"

using namespace Drawing;
using namespace ItemForge;

// The list is held at one width whatever the rules come to be called: a name is
// typed a letter at a time, and a list that widened with it would move the
// editor it is typed in. A longer name is cut short in its row.
#define IP_LIST_WIDTH		170

// The least the list is shown in: both captions and six rows. With more it
// scrolls.
#define IP_LIST_MIN_HEIGHT	(2 * MM_CAPTION_HEIGHT + 6 * MM_ROW_HEIGHT)

// Under the list: what adds a tier or a rule, clear of the last row.
#define IP_FOOTER_GAP		6
#define IP_FOOTER_HEIGHT	(IP_FOOTER_GAP + MM_TEXT_HEIGHT + 2)
#define IP_ADD_INSET		2

#define IP_SECTION_GAP		8
#define IP_ACTION_GAP		14
#define IP_PAGE_GAP			16
#define IP_OWN_GAP			8
#define IP_BOUND_GAP		6
#define IP_INPUT_MIN		150
#define IP_ARROW_ROOM		6
#define IP_COMBO_ROWS		9

// A bound is a count of sockets or an item's level, neither of which has more
// digits than this.
#define IP_BOUND_DIGITS		2

// The lines the preview takes: what it is of, the label and the description.
#define IP_PREVIEW_LINE		(MM_TEXT_HEIGHT + 4)
#define IP_PREVIEW_HEIGHT	(3 * IP_PREVIEW_LINE)

#define IP_TIER_ROWS		5
#define IP_MATCH_ROWS		8
#define IP_LOOK_ROWS		6

#define IP_LABEL_COLOR		Gold
#define IP_LABEL_HOVER		Tan
#define IP_VALUE_COLOR		Silver

// A rule's row is numbered clear of every tier's.
#define IP_RULE_ID_OFFSET	100000

#define IP_TIERS_CAPTION	"Tiers"
#define IP_TIERS_HELP \
	"A tier is a look shared by every rule put in it: what the item is called, " \
	"how it is marked on the map and how it is announced."
#define IP_RULES_CAPTION	"Rules"
#define IP_RULES_HELP \
	"Rules are tried top to bottom and the first an item matches decides how it is " \
	"shown. An item no rule matches is left to the filter source."

#define IP_NEW_TIER_NAME	"New tier"
#define IP_RULES_GROUP		"Rules"

namespace {
	const char* const NotifyDefaultLabel = "Item's own colour";
	const char* const NotifyOffLabel = "Not announced";

	// The text colours a notification can be said in, by the game's number.
	const char* const NotifyColorLabels[] = {
		"White", "Red", "Green", "Blue", "Gold", "Gray", "Black", "Tan", "Orange",
		"Yellow", "Dark green", "Purple",
	};
	const int NotifyColorCount = sizeof(NotifyColorLabels) / sizeof(NotifyColorLabels[0]);

	const char* const DoesLabels[] = { "Shows the item", "Hides the item" };

	Texthook* FieldLabel(HookGroup* group, const char* text) {
		Texthook* label = new Texthook(group, 0, 0, text);
		label->SetColor(IP_LABEL_COLOR);
		label->SetActive(false);
		return label;
	}

	Texthook* Link(HookGroup* group, const char* text, OnClick clicked, void* self) {
		Texthook* action = new Texthook(group, 0, 0, text);
		action->SetColor(IP_LABEL_COLOR);
		action->SetHoverColor(IP_LABEL_HOVER);
		action->SetLeftCallback(clicked, self);
		action->SetActive(false);
		return action;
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

	// Puts text in a box that is not being typed in, where it holds other text.
	void ShowText(Inputhook* box, const std::string& text) {
		if (box->IsFocused() || box->GetText() == text)
			return;
		box->SetText("%s", text.c_str());
		box->SetTextPos(0);
	}

	// What a rule goes by in its row where it has no name: what it asks.
	std::string RuleLabel(const ItemForge::Rule& rule) {
		std::string label = !rule.name.empty() ? rule.name :
			!rule.condition.empty() ? rule.condition : "Every item";
		if (!rule.enabled)
			label = "(off) " + label;
		if (rule.hide)
			label += " - hidden";
		return label;
	}

	ItemAttributes* LookUpItem(const std::string& code) {
		std::map<std::string, ItemAttributes*>::iterator found = ItemAttributeMap.find(code);
		return found == ItemAttributeMap.end() ? NULL : found->second;
	}

	// One line for a label the game would write on several.
	std::string OneLine(std::string text) {
		size_t at = 0;
		while ((at = text.find('\n', at)) != std::string::npos)
			text.replace(at, 1, "  |  ");
		return text;
	}

	int TierId(int index) { return 1000 + index; }
	int RuleId(int flat) { return 1000 + IP_RULE_ID_OFFSET + flat; }
}

ItemPanel::ItemPanel(UI* ui, std::string name, Shared* shared) :
		MarkerPanel(ui, name, Settings::Category::Items), shared(shared), seenRevision(0),
		modelStamp(1), built(false), editingKind(NoKind), editingTier(-1), editingGroup(-1),
		editingRule(-1), page(MatchesPage), ownLabel(false), ownPing(false), ownNotify(false),
		ownTracking(false), ruleSetsIcon(false), ruleLine(MapIconOverride::LineUnchanged),
		pingIndex(0), notifyIndex(0), tierIndex(0), doesIndex(0), qualityIndex(0),
		etherealIndex(0), tracked(true), enabled(true), previewStamp(0),
		previewPage(MatchesPage), wantAddTier(false), wantAddRule(false), wantRemove(false),
		wantMove(0), wantPage(-1), removeAsked(false), labelsStamp(0), pingWidth(0),
		notifyWidth(0), tierWidth(0), doesWidth(0), qualityWidth(0), etherealWidth(0),
		boundWidth(0), ownWidth(0) {
	static_assert(ExtraIdBase == 1000, "the rows are numbered from where a panel's own start");
	model = shared->Get();
	seenRevision = shared->Revision();
}

// Built as the panel first draws, which is on the thread that can measure text.
void ItemPanel::BuildControls() {
	built = true;

	nameLabel = FieldLabel(tab, "Name");
	nameBox = Box(tab, IP_INPUT_MIN, "");
	nameBox->SetSelectOnFocus(true);

	// The two pages a rule is edited on.
	matchesTab = Link(tab, "Matches", OnMatchesClicked, this);
	lookTab = Link(tab, "Look", OnLookClicked, this);

	std::vector<std::string> does(DoesLabels, DoesLabels + 2);
	doesLabel = FieldLabel(tab, "Does");
	doesWidth = ComboWidth(does);
	doesBox = Combo(tab, doesWidth, &doesIndex, does);
	enabledCheck = Check(tab, &enabled, "On");

	itemsLabel = FieldLabel(tab, "Items");
	itemsBox = Box(tab, IP_INPUT_MIN, "Any item");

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

	descriptionLabel = FieldLabel(tab, "Description");
	descriptionBox = Box(tab, IP_INPUT_MIN, "Added to the item's properties");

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

	previewLabel = FieldLabel(tab, "In game");
	previewLabel->SetColor(Grey);
	previewText = FieldLabel(tab, "");
	previewText->SetColor(White);
	previewDescription = FieldLabel(tab, "");
	previewDescription->SetColor(White);

	addTierAction = Link(tab, "+ Add tier", OnAddTierClicked, this);
	addTierAction->SetActive(true);
	addRuleAction = Link(tab, "+ Add rule", OnAddRuleClicked, this);
	addRuleAction->SetActive(true);
	upAction = Link(tab, "Move up", OnUpClicked, this);
	downAction = Link(tab, "Move down", OnDownClicked, this);
	removeAction = Link(tab, "Remove", OnRemoveClicked, this);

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
	if (editingKind == TierKind && editingTier < (int)model.tiers.size()) {
		LoadTier(editingTier);
	} else if (editingKind == RuleKind && editingGroup < (int)model.groups.size() &&
			editingRule < (int)model.groups[editingGroup].rules.size()) {
		LoadRule(editingGroup, editingRule);
	} else {
		LoadNothing();
		list->SelectFirst();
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
	if (labelsStamp == modelStamp)
		return;
	labelsStamp = modelStamp;
	ruleAt.clear();
	ruleLabels.clear();
	for (unsigned int g = 0; g < model.groups.size(); g++) {
		for (unsigned int r = 0; r < model.groups[g].rules.size(); r++) {
			ruleAt.push_back({ g, r });
			ruleLabels.push_back(RuleLabel(model.groups[g].rules[r]));
		}
	}
}

int ItemPanel::FlatIndex(int group, int index) const {
	for (unsigned int flat = 0; flat < ruleAt.size(); flat++)
		if ((int)ruleAt[flat].first == group && (int)ruleAt[flat].second == index)
			return (int)flat;
	return -1;
}

void ItemPanel::DropFocus() {
	Inputhook* boxes[] = { nameBox, labelBox, itemsBox, socketsMinBox, socketsMaxBox,
		levelMinBox, levelMaxBox, moreBox, descriptionBox };
	for (Inputhook* box : boxes)
		box->SetFocused(false);
}

void ItemPanel::LoadNothing() {
	DropFocus();
	editingKind = NoKind;
	editingTier = editingGroup = editingRule = -1;
	removeAsked = false;
	previewStamp = 0;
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
}

void ItemPanel::LoadTier(int index) {
	DropFocus();
	editingKind = TierKind;
	editingTier = index;
	editingGroup = editingRule = -1;
	removeAsked = false;
	previewStamp = 0;

	tier = model.tiers[index];
	nameBox->SetText("%s", tier.name.c_str());
	nameBox->SetTextPos(0);
	nameBox->SetPlaceholder("");
	ShowLook(tier.look, AllParts);
}

void ItemPanel::LoadRule(int group, int index) {
	DropFocus();
	editingKind = RuleKind;
	editingTier = -1;
	editingGroup = group;
	editingRule = index;
	removeAsked = false;
	previewStamp = 0;

	rule = model.groups[group].rules[index];
	rows = loadedRows = ConditionRows::Read(rule.condition);
	enabled = rule.enabled;
	doesIndex = rule.hide ? 1 : 0;
	qualityIndex = rows.quality;
	etherealIndex = rows.ethereal;

	nameBox->SetText("%s", rule.name.c_str());
	nameBox->SetTextPos(0);
	itemsBox->SetText("%s", rows.items.c_str());
	itemsBox->SetTextPos(0);
	moreBox->SetText("%s", rows.more.c_str());
	moreBox->SetTextPos(0);
	WriteBound(socketsMinBox, rows.minSockets);
	WriteBound(socketsMaxBox, rows.maxSockets);
	WriteBound(levelMinBox, rows.minLevel);
	WriteBound(levelMaxBox, rows.maxLevel);
	descriptionBox->SetText("%s", rule.description.c_str());
	descriptionBox->SetTextPos(0);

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
	Tier& kept = candidate.tiers[editingTier];

	// A name another tier has, or no name, is not taken: the tier keeps the one
	// it had, and its box says so once it is left.
	std::string typed = Trim(nameBox->GetText());
	std::string had = kept.name;
	if (!typed.empty() && typed != had)
		RenameTier(candidate, had, typed);
	if (!nameBox->IsFocused())
		ShowText(nameBox, candidate.tiers[editingTier].name);

	kept.look.marker = tier.look.marker;
	kept.look.label = labelBox->GetText();
	kept.look.pingLevel = pingIndex;
	if (notifyIndex < notifyValues.size())
		kept.look.notify = notifyValues[notifyIndex];
	kept.look.noTracking = !tracked;

	Normalize(candidate);
	if (candidate != model) {
		model = candidate;
		Commit();
	}
	// The marker is left as the editor holds it, which is what it edits.
	MapIconStyle marker = tier.look.marker;
	tier = model.tiers[editingTier];
	tier.look.marker = marker;
}

void ItemPanel::CollectRule() {
	ItemForge::Rule kept = model.groups[editingGroup].rules[editingRule];
	kept.name = Trim(nameBox->GetText());
	kept.enabled = enabled;
	kept.hide = doesIndex == 1;
	kept.description = descriptionBox->GetText();

	// The condition is written again only when a row has changed, so one that
	// was pasted in is not put in the rows' order just for being looked at.
	rows.items = Trim(itemsBox->GetText());
	rows.quality = qualityIndex;
	rows.ethereal = etherealIndex;
	rows.minSockets = ReadBound(socketsMinBox);
	rows.maxSockets = ReadBound(socketsMaxBox);
	rows.minLevel = ReadBound(levelMinBox);
	rows.maxLevel = ReadBound(levelMaxBox);
	rows.more = Trim(moreBox->GetText());
	if (rows != loadedRows) {
		kept.condition = ConditionRows::Write(rows);
		loadedRows = rows;
	}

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
	candidate.groups[editingGroup].rules[editingRule] = kept;
	Normalize(candidate);
	bool changed = candidate != model;
	if (changed) {
		model = candidate;
		Commit();
	}
	if (retiered) {
		// The controls are filled again from what the rule now is.
		LoadRule(editingGroup, editingRule);
	} else {
		rule = model.groups[editingGroup].rules[editingRule];
	}

	// What the rule leaves to its tier follows the tier, and cannot be set.
	const Tier* in = rule.tier.empty() ? NULL : FindTier(model, rule.tier);
	ruleBase = in ? in->look.marker : Look().marker;
	Look resolved = Resolve(model, rule);
	unsigned int followed = 0;
	if (in) {
		followed = (ownLabel ? 0 : Label) | (ownPing ? 0 : PingLevel) |
			(ownNotify ? 0 : Notify) | (ownTracking ? 0 : NoTracking);
	}
	ShowLook(resolved, followed);
	labelBox->SetEnabled(!in || ownLabel);
	pingBox->SetEnabled(!in || ownPing);
	notifyBox->SetEnabled(!in || ownNotify);
	trackedCheck->SetEnabled(!in || ownTracking);

	// Read the way the game will read it, group and all, to say what is wrong
	// with it where something is.
	if (changed || previewStamp == 0) {
		Filter one;
		ItemForge::Group group;
		group.condition = model.groups[editingGroup].condition;
		group.rules.push_back(rule);
		one.groups.push_back(group);
		Compiled compiled(one, ItemDisplay::FilterSettings());
		conditionProblem = compiled.Problems().empty() ? std::string() :
			compiled.Problems()[0].message;
	}
}

void ItemPanel::DoRequests() {
	if (wantPage >= 0) {
		page = (unsigned int)wantPage;
		wantPage = -1;
		DropFocus();
	}

	if (wantAddTier) {
		wantAddTier = false;
		Tier added;
		added.name = IP_NEW_TIER_NAME;
		model.tiers.push_back(added);
		Commit();
		int index = (int)model.tiers.size() - 1;
		list->SetSelected(TierId(index));
		LoadTier(index);
	}

	if (wantAddRule) {
		wantAddRule = false;
		if (model.groups.empty()) {
			ItemForge::Group group;
			group.name = IP_RULES_GROUP;
			model.groups.push_back(group);
		}
		// Off until it is ticked on: a rule with no condition yet matches every
		// item there is.
		ItemForge::Rule added;
		added.enabled = false;
		model.groups.back().rules.push_back(added);
		Commit();
		int group = (int)model.groups.size() - 1;
		int index = (int)model.groups[group].rules.size() - 1;
		list->SetSelected(RuleId(FlatIndex(group, index)));
		page = MatchesPage;
		LoadRule(group, index);
	}

	int move = wantMove;
	wantMove = 0;
	if (move != 0 && editingKind == TierKind) {
		int target = editingTier + move;
		if (target >= 0 && target < (int)model.tiers.size()) {
			std::swap(model.tiers[editingTier], model.tiers[target]);
			Commit();
			editingTier = target;
			list->SetSelected(TierId(target));
			removeAsked = false;
		}
	} else if (move != 0 && editingKind == RuleKind) {
		int flat = FlatIndex(editingGroup, editingRule);
		int target = flat + move;
		if (flat >= 0 && target >= 0 && target < (int)ruleAt.size()) {
			std::pair<unsigned int, unsigned int> to = ruleAt[target];
			std::vector<ItemForge::Rule>& from = model.groups[editingGroup].rules;
			if ((int)to.first == editingGroup) {
				std::swap(from[editingRule], from[to.second]);
			} else {
				// Across into the group next door, at the end it was nearest.
				ItemForge::Rule moved = from[editingRule];
				from.erase(from.begin() + editingRule);
				std::vector<ItemForge::Rule>& into = model.groups[to.first].rules;
				into.insert(move < 0 ? into.end() : into.begin(), moved);
				to.second = move < 0 ? (unsigned int)into.size() - 1 : 0;
			}
			Commit();
			editingGroup = (int)to.first;
			editingRule = (int)to.second;
			list->SetSelected(RuleId(FlatIndex(editingGroup, editingRule)));
			removeAsked = false;
		}
	}

	if (wantRemove) {
		wantRemove = false;
		if (editingKind != NoKind && !removeAsked) {
			removeAsked = true;
		} else if (editingKind == TierKind) {
			RemoveTier(model, model.tiers[editingTier].name);
			Commit();
			int next = (std::min)(editingTier, (int)model.tiers.size() - 1);
			if (next >= 0) {
				list->SetSelected(TierId(next));
				LoadTier(next);
			} else {
				LoadNothing();
				list->SelectFirst();
			}
		} else if (editingKind == RuleKind) {
			int flat = FlatIndex(editingGroup, editingRule);
			std::vector<ItemForge::Rule>& from = model.groups[editingGroup].rules;
			from.erase(from.begin() + editingRule);
			Commit();
			int next = (std::min)(flat, (int)ruleAt.size() - 1);
			if (next >= 0) {
				list->SetSelected(RuleId(next));
				LoadRule((int)ruleAt[next].first, (int)ruleAt[next].second);
			} else {
				LoadNothing();
				list->SelectFirst();
			}
		}
	}
}

void ItemPanel::UpdateActions() {
	bool up = false, down = false;
	if (editingKind == TierKind) {
		up = editingTier > 0;
		down = editingTier + 1 < (int)model.tiers.size();
	} else if (editingKind == RuleKind) {
		int flat = FlatIndex(editingGroup, editingRule);
		up = flat > 0;
		down = flat >= 0 && flat + 1 < (int)ruleAt.size();
	}
	upAction->SetEnabled(up);
	downAction->SetEnabled(down);

	const char* remove = removeAsked ? "Remove?" : "Remove";
	if (removeAction->GetText().compare(remove) != 0) {
		removeAction->SetText("%s", remove);
		removeAction->SetColor(removeAsked ? Red : IP_LABEL_COLOR);
	}

	matchesTab->SetColor(page == MatchesPage ? White : IP_LABEL_COLOR);
	lookTab->SetColor(page == LookPage ? White : IP_LABEL_COLOR);

	if (problemText->GetText() != conditionProblem)
		problemText->SetText("%s", conditionProblem.c_str());

	// With no name of its own a rule goes by what it asks, which is what the box
	// says in the place of one.
	if (editingKind == RuleKind && rule.name.empty()) {
		std::string said = rule.condition.empty() ? "Every item" : rule.condition;
		if (nameBox->GetPlaceholder() != said)
			nameBox->SetPlaceholder(said);
	}
}

// The item as the game would name it, on an item made up from what the rule in
// hand asks for. Worked out again only when the filter has changed.
void ItemPanel::UpdatePreview() {
	if (editingKind == NoKind || previewStamp == modelStamp)
		return;
	previewStamp = modelStamp;

	// A tier is shown as a rule in it that sets nothing of its own.
	ItemForge::Rule shownRule;
	ConditionRows::Rows shownRows;
	if (editingKind == TierKind) {
		shownRule.tier = model.tiers[editingTier].name;
		shownRule.sets = 0;
	} else {
		shownRule = rule;
		shownRows = rows;
	}

	ItemSample::Sample sample(shownRows, LookUpItem);
	ItemSample::Shown shown = ItemSample::Show(model, shownRule, sample,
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

void ItemPanel::Sync() {
	if (!built)
		BuildControls();

	if (shared->Revision() != seenRevision)
		TakeModel();
	RefreshRules();
	DoRequests();

	// What the list says is picked, as a tier or a rule of the model.
	int selected = list->GetSelected();
	Kind kind = NoKind;
	int tierAt = -1, group = -1, index = -1;
	if (selected >= RuleId(0)) {
		int flat = selected - RuleId(0);
		if (flat < (int)ruleAt.size()) {
			kind = RuleKind;
			group = (int)ruleAt[flat].first;
			index = (int)ruleAt[flat].second;
		}
	} else if (selected >= TierId(0) && selected - TierId(0) < (int)model.tiers.size()) {
		kind = TierKind;
		tierAt = selected - TierId(0);
	}
	if (kind == NoKind && selected >= 0)
		list->SelectFirst();

	if (kind != editingKind || tierAt != editingTier || group != editingGroup ||
			index != editingRule) {
		if (kind == TierKind)
			LoadTier(tierAt);
		else if (kind == RuleKind)
			LoadRule(group, index);
		else
			LoadNothing();
	}

	if (editingKind == TierKind)
		CollectTier();
	else if (editingKind == RuleKind)
		CollectRule();
	UpdatePreview();
	UpdateActions();
}

void ItemPanel::AppendRows(std::vector<MarkerListRow>& listed) {
	RefreshRules();
	listed.push_back(MarkerListRow::Caption(IP_TIERS_CAPTION, IP_TIERS_HELP));
	for (unsigned int i = 0; i < model.tiers.size(); i++)
		listed.push_back(MarkerListRow::Marker(TierId((int)i), model.tiers[i].name,
			model.tiers[i].look.marker, model.tiers[i].look.label));

	listed.push_back(MarkerListRow::Caption(IP_RULES_CAPTION, IP_RULES_HELP));
	for (unsigned int flat = 0; flat < ruleAt.size(); flat++) {
		const ItemForge::Group& group = model.groups[ruleAt[flat].first];
		const ItemForge::Rule& each = group.rules[ruleAt[flat].second];
		// A group is named over its rules where there is more than one of them
		// to tell apart.
		if (ruleAt[flat].second == 0 && model.groups.size() > 1 && !group.name.empty())
			listed.push_back(MarkerListRow::Caption(group.name));
		MapIconStyle style = each.hide ? Look().marker : Resolve(model, each).marker;
		listed.push_back(MarkerListRow::Marker(RuleId((int)flat), ruleLabels[flat], style,
			each.condition));
	}
}

void ItemPanel::MeasureExtra(unsigned int& listWidth, unsigned int& labelWidth,
		unsigned int& detailMinWidth, unsigned int& detailHeight,
		unsigned int& listMinHeight) {
	listWidth = IP_LIST_WIDTH;
	listMinHeight = (std::min)(listMinHeight, (unsigned int)IP_LIST_MIN_HEIGHT);
	if (!built)
		return;

	Texthook* labels[] = { nameLabel, labelLabel, pingLabel, notifyLabel, trackingLabel,
		doesLabel, itemsLabel, qualityLabel, etherealLabel, socketsLabel, levelLabel,
		moreLabel, tierLabel, descriptionLabel };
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
			(unsigned int)IP_INPUT_MIN));
	detailMinWidth = (std::max)(detailMinWidth,
		(std::max)(editorWidth, labelWidth + ownWidth + widest));

	// The name, then the taller of a tier's rows and editor and either of a
	// rule's pages under its headings, then the preview and what acts on the
	// one in hand.
	unsigned int tierHeight = IP_TIER_ROWS * MAP_ICON_ROW_HEIGHT + IP_SECTION_GAP +
		editorHeight;
	unsigned int matchesHeight = (2 + IP_MATCH_ROWS) * MAP_ICON_ROW_HEIGHT;
	unsigned int lookHeight = (2 + IP_LOOK_ROWS) * MAP_ICON_ROW_HEIGHT + IP_SECTION_GAP +
		editorHeight;
	detailHeight = (std::max)(detailHeight,
		(std::max)(tierHeight, (std::max)(matchesHeight, lookHeight)) + IP_SECTION_GAP +
		IP_PREVIEW_HEIGHT + IP_SECTION_GAP + MM_TEXT_HEIGHT);
}

unsigned int ItemPanel::ListFooterHeight() {
	return IP_FOOTER_HEIGHT;
}

void ItemPanel::LayoutExtra(int selectedId, unsigned int listX, unsigned int listWidth,
		unsigned int footerY, unsigned int detailX, unsigned int detailY,
		unsigned int detailWidth, unsigned int labelWidth) {
	if (!built)
		return;

	addTierAction->SetBaseX(listX + IP_ADD_INSET);
	addTierAction->SetBaseY(footerY + IP_FOOTER_GAP);
	addRuleAction->SetBaseX(listX + IP_ADD_INSET + addTierAction->GetXSize() + IP_ACTION_GAP);
	addRuleAction->SetBaseY(footerY + IP_FOOTER_GAP);

	bool onTier = editingKind == TierKind;
	bool onRule = editingKind == RuleKind;
	bool matches = onRule && page == MatchesPage;
	bool look = onTier || (onRule && page == LookPage);
	bool tiered = onRule && !rule.tier.empty();

	Hook* always[] = { nameLabel, nameBox, previewLabel, previewText, previewDescription,
		upAction, downAction, removeAction };
	for (Hook* control : always)
		control->SetActive(onTier || onRule);
	Hook* rulePages[] = { matchesTab, lookTab };
	for (Hook* control : rulePages)
		control->SetActive(onRule);
	Hook* matchControls[] = { doesLabel, doesBox, enabledCheck, itemsLabel, itemsBox,
		qualityLabel, qualityBox, etherealLabel, etherealBox, socketsLabel, socketsMinBox,
		socketsTo, socketsMaxBox, levelLabel, levelMinBox, levelTo, levelMaxBox, moreLabel,
		moreBox, problemText };
	for (Hook* control : matchControls)
		control->SetActive(matches);
	Hook* lookControls[] = { labelLabel, labelBox, pingLabel, pingBox, notifyLabel, notifyBox,
		trackingLabel, trackedCheck };
	for (Hook* control : lookControls)
		control->SetActive(look);
	Hook* ownControls[] = { ownLabelCheck, ownPingCheck, ownNotifyCheck, ownTrackingCheck };
	for (Hook* control : ownControls)
		control->SetActive(look && tiered);
	Hook* ruleLook[] = { tierLabel, tierBox, descriptionLabel, descriptionBox };
	for (Hook* control : ruleLook)
		control->SetActive(onRule && page == LookPage);
	tierEditor->SetActive(onTier);
	ruleEditor->SetActive(onRule && page == LookPage && tiered);
	loneEditor->SetActive(onRule && page == LookPage && !tiered);
	if (!onTier && !onRule)
		return;

	// A tier's controls can always be set; a rule's are greyed where they
	// follow its tier, which CollectRule() sees to.
	if (onTier) {
		labelBox->SetEnabled(true);
		pingBox->SetEnabled(true);
		notifyBox->SetEnabled(true);
		trackedCheck->SetEnabled(true);
	}

	unsigned int controlX = detailX + labelWidth;
	unsigned int controlWidth = detailWidth > labelWidth ? detailWidth - labelWidth : 0;
	unsigned int y = detailY;

	// A label in its column and what it names beside it, on one row.
	auto place = [&](Texthook* label, Hook* control, unsigned int x) {
		label->SetBaseX(detailX);
		label->SetBaseY(MapIconhook::RowY(y, label));
		control->SetBaseX(x);
		control->SetBaseY(MapIconhook::RowY(y, control));
	};
	// The same for a row of the look, which a rule in a tier starts with the
	// tick that makes the row its own.
	unsigned int lookX = controlX + (tiered ? ownWidth : 0);
	unsigned int lookWidth = controlWidth > (tiered ? ownWidth : 0) ?
		controlWidth - (tiered ? ownWidth : 0) : 0;
	auto placeLook = [&](Texthook* label, Checkhook* own, Hook* control) {
		place(label, control, lookX);
		own->SetBaseX(controlX);
		own->SetBaseY(MapIconhook::RowY(y, own));
	};
	auto placeBounds = [&](Texthook* label, Inputhook* min, Texthook* to, Inputhook* max) {
		place(label, min, controlX);
		to->SetBaseX(controlX + min->GetXSize() + IP_BOUND_GAP);
		to->SetBaseY(MapIconhook::RowY(y, to));
		max->SetBaseX(to->GetBaseX() + to->GetXSize() + IP_BOUND_GAP);
		max->SetBaseY(MapIconhook::RowY(y, max));
	};

	place(nameLabel, nameBox, controlX);
	nameBox->SetXSize(controlWidth);
	y += MAP_ICON_ROW_HEIGHT;

	if (onRule) {
		matchesTab->SetBaseX(controlX);
		matchesTab->SetBaseY(MapIconhook::RowY(y, matchesTab));
		lookTab->SetBaseX(controlX + matchesTab->GetXSize() + IP_PAGE_GAP);
		lookTab->SetBaseY(MapIconhook::RowY(y, lookTab));
		y += MAP_ICON_ROW_HEIGHT;
	}

	if (matches) {
		place(doesLabel, doesBox, controlX);
		enabledCheck->SetBaseX(controlX + doesBox->GetXSize() + IP_OWN_GAP);
		enabledCheck->SetBaseY(MapIconhook::RowY(y, enabledCheck));
		y += MAP_ICON_ROW_HEIGHT;

		place(itemsLabel, itemsBox, controlX);
		itemsBox->SetXSize(controlWidth);
		y += MAP_ICON_ROW_HEIGHT;
		place(qualityLabel, qualityBox, controlX);
		y += MAP_ICON_ROW_HEIGHT;
		place(etherealLabel, etherealBox, controlX);
		y += MAP_ICON_ROW_HEIGHT;
		placeBounds(socketsLabel, socketsMinBox, socketsTo, socketsMaxBox);
		y += MAP_ICON_ROW_HEIGHT;
		placeBounds(levelLabel, levelMinBox, levelTo, levelMaxBox);
		y += MAP_ICON_ROW_HEIGHT;
		place(moreLabel, moreBox, controlX);
		moreBox->SetXSize(controlWidth);
		y += MAP_ICON_ROW_HEIGHT;
		problemText->SetBaseX(controlX);
		problemText->SetBaseY(MapIconhook::RowY(y, problemText));
		y += MAP_ICON_ROW_HEIGHT;
	}

	if (look) {
		if (onRule) {
			place(tierLabel, tierBox, controlX);
			y += MAP_ICON_ROW_HEIGHT;
		}
		placeLook(labelLabel, ownLabelCheck, labelBox);
		labelBox->SetXSize(lookWidth);
		y += MAP_ICON_ROW_HEIGHT;
		placeLook(pingLabel, ownPingCheck, pingBox);
		y += MAP_ICON_ROW_HEIGHT;
		placeLook(notifyLabel, ownNotifyCheck, notifyBox);
		y += MAP_ICON_ROW_HEIGHT;
		placeLook(trackingLabel, ownTrackingCheck, trackedCheck);
		y += MAP_ICON_ROW_HEIGHT;
		if (onRule) {
			place(descriptionLabel, descriptionBox, controlX);
			descriptionBox->SetXSize(controlWidth);
			y += MAP_ICON_ROW_HEIGHT;
		}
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
	unsigned int x = detailX;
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
	DropFocus();
}

// What stops the filter being saved first, then why the rules in it are not
// being used, then what is in the way of the one in hand.
std::string ItemPanel::GetStatus() {
	std::string status = MarkerPanel::GetStatus();
	if (!status.empty())
		return status;
	if (!(*BH::MiscToggles2)["Advanced Item Display"].state)
		return "Not used while Advanced item display is off";
	if (!ItemDisplay::ForgeEnabled())
		return "Not used while Use Forge item rules is off";

	if (editingKind == TierKind && removeAsked) {
		unsigned int used = RulesUsing(model, model.tiers[editingTier].name);
		if (used > 0)
			return std::to_string(used) + (used == 1 ? " rule keeps" : " rules keep") +
				" its look";
	}
	if (editingKind == RuleKind) {
		if (!conditionProblem.empty())
			return "Matches nothing: " + conditionProblem;
		if (!rule.enabled)
			return "Off: tick On once it asks what you want";
	}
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

bool ItemPanel::OnLookClicked(bool up, Hook* hook, void* self) {
	if (up)
		((ItemPanel*)self)->wantPage = LookPage;
	return true;
}
