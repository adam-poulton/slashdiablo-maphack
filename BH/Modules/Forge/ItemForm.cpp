#include "ItemForm.h"
#include <algorithm>
#include <set>
#include <tuple>
#include "ForgeControls.h"
#include "FormPage.h"
#include "../Item/Item.h"
#include "../../Catalogue/BaseItemCatalogue.h"
#include "../../Catalogue/SetCatalogue.h"
#include "../../Catalogue/UniqueCatalogue.h"
#include "../../ItemDescription.h"
#include "../../StringUtil.h"
#include "../../Drawing/Layout/Flexhook.h"
#include "../../Drawing/Organisms/Completionhook/Completionhook.h"
#include "../../Drawing/Organisms/MapIconhook/MapIconhook.h"

using namespace Drawing;
using namespace ForgeControls;
using MadeItem::Choice;
using MadeItem::Fields;

#define IF_BOX_LEAST		150
#define IF_TICK_GAP			Tokens::Space::L

// How many items the list offers of those that fit, and the digits of a level.
#define IF_MOST_OFFERED		60
#define IF_LEVEL_DIGITS		2
#define IF_MOST_SOCKETS		6

#define IF_HINT				"Search by name, such as Shako"
#define IF_NOT_FOUND		"No item goes by that name."

namespace {
	ItemAttributes* LookUp(const std::string& code) {
		const std::map<std::string, ItemAttributes*>::iterator found = ItemAttributeMap.find(code);
		return found == ItemAttributeMap.end() ? NULL : found->second;
	}

	std::vector<std::string> SocketLabels(unsigned int most) {
		std::vector<std::string> offered = { "None" };
		for (unsigned int sockets = 1; sockets <= most; sockets++)
			offered.push_back(std::to_string(sockets));
		return offered;
	}

	std::vector<std::string> QualityLabels(unsigned int plainest) {
		std::vector<std::string> offered;
		for (unsigned int quality = plainest; quality < MadeItem::QualityCount; quality++)
			offered.push_back(MadeItem::QualityLabel(quality));
		return offered;
	}

	// What a base is, beside its name: an exceptional or elite one is said to be.
	std::string SaidOf(const Catalogue::Source& base) {
		const char* const grade = base.tier == ItemDescription::TierElite ? "Elite " :
			base.tier == ItemDescription::TierExceptional ? "Exceptional " : "";
		return grade + base.itemType;
	}
}

ItemForm::ItemForm(HookGroup* tab, FormPage* page, ConditionForm::Checker checker) :
		page(page), stats(NULL), picked(-1), naming(-1), wantFocus(false), notFound(false),
		labelWidth(0), minWidth(0), qualityIndex(MadeItem::Normal), qualityFirst(0), socketsIndex(0),
		socketsOffered(0), ethereal(false), identified(true), runeword(false) {
	typedef Flexhook::Rule Rule;
	auto labelled = [&](Flexhook* row, const char* text) {
		Texthook* label = row->Add(FieldLabel(row->GetContent(), text));
		label->SetActive(true);
		labels.push_back({ row, label });
		labelWidth = (std::max)(labelWidth, label->GetNaturalXSize() + MAP_ICON_LABEL_GAP);
		return row;
	};
	auto pair = [&]() {
		Flexhook* row = page->MakeRow();
		FieldPairs::MakePair(row, MAP_ICON_ROW_HEIGHT);
		return row;
	};
	auto field = [&](Flexhook* row) {
		Flexhook* made = row->Add(new Flexhook(row->GetContent(), Flexhook::Row));
		made->SetTextLine(MAP_ICON_ROW_TEXT_TOP);
		fields.Add(row, made);
		return made;
	};

	itemRow = labelled(page->MakeRow(), "Item");
	itemBox = itemRow->Add(Box(itemRow->GetContent(), IF_BOX_LEAST, IF_HINT), Rule::Grow());
	itemBox->SetActive(true);
	// At rest it has the name of the item, which is typed over to look for another.
	itemBox->SetSelectOnFocus(true);
	itemList = new Completionhook(itemBox, [this](const std::string& text, unsigned int) {
		Completions found;
		found.length = (unsigned int)text.size();
		for (const Choice* choice : MadeItem::Find(choices, text, IF_MOST_OFFERED)) {
			Completion each;
			each.label = each.insert = choice->name;
			each.detail = choice->said;
			each.caret = (unsigned int)each.insert.size();
			each.id = (int)(choice - choices.data());
			found.offered.push_back(each);
		}
		return found;
	});
	itemList->SetOnPicked([this](int id) { picked = id; });
	noneRow = labelled(page->MakeRow(), "");
	Texthook* none = noneRow->Add(FieldLabel(noneRow->GetContent(), IF_NOT_FOUND));
	none->SetColor(Tokens::Text::Muted);
	none->SetActive(true);

	// The two dropdowns are as wide as each other, one over the other.
	const std::vector<std::string> qualities = QualityLabels(0);
	const unsigned int comboWidth = (std::max)(ComboWidth(qualities),
		ComboWidth(SocketLabels(IF_MOST_SOCKETS)));
	kindRow = pair();
	Flexhook* line = labelled(field(kindRow), "Quality");
	qualityBox = line->Add(Combo(line->GetContent(), comboWidth, &qualityIndex, qualities),
		Rule::Kept());
	qualityBox->SetActive(true);
	line = labelled(field(kindRow), "Item level");
	const std::string usual = std::to_string(ItemSample::DefaultLevel);
	levelBox = line->Add(Box(line->GetContent(), NumberWidth(IF_LEVEL_DIGITS, usual.c_str()),
		usual.c_str()), Rule::Kept());
	levelBox->SetSelectOnFocus(true);
	levelBox->SetActive(true);

	socketsRow = pair();
	line = labelled(field(socketsRow), "Sockets");
	socketsBox = line->Add(Combo(line->GetContent(), comboWidth, &socketsIndex, SocketLabels(0)),
		Rule::Kept());
	socketsBox->SetActive(true);
	line = field(socketsRow);
	line->SetGap(IF_TICK_GAP);
	auto tick = [&](bool* value, const char* text) {
		Checkhook* made = line->Add(Check(line->GetContent(), value, text));
		made->SetActive(true);
		return made;
	};
	etherealCheck = tick(&ethereal, "Ethereal");
	identifiedCheck = tick(&identified, "Identified");
	runewordCheck = tick(&runeword, "Runeword");

	stats = new ConditionForm(tab, page, ConditionForm::Having, checker);
	minWidth = (std::max)(stats->MinWidth(), (std::max)((unsigned int)IF_BOX_LEAST,
		line->GetNaturalXSize()));
}

// Bases first, so that of two things by one name the plain one is ahead. A unique
// that comes in several kinds, as the facet does, is the same item until it is
// identified, and is offered once.
void ItemForm::ReadChoices() {
	if (!choices.empty() || !BaseItemCatalogue::Loaded() || !UniqueCatalogue::Loaded() ||
			!SetCatalogue::Loaded())
		return;
	std::vector<Choice> read;
	std::set<std::tuple<std::string, std::string, unsigned int>> held;
	auto add = [&](const Choice& choice) {
		if (!choice.name.empty() && LookUp(choice.code) &&
				held.insert(std::make_tuple(choice.name, choice.code, choice.quality)).second)
			read.push_back(choice);
	};
	for (const Catalogue::Source& base : BaseItemCatalogue::Sources())
		add(Choice(base.name, SaidOf(base), base.baseCode));
	for (const Catalogue::Source& unique : UniqueCatalogue::Sources())
		add(Choice(unique.name, "Unique " + unique.baseName, unique.baseCode, MadeItem::Unique,
			(unsigned int)(std::max)(unique.level, 0)));
	for (const Catalogue::Source& piece : SetCatalogue::Pieces())
		add(Choice(piece.name, "Set " + piece.baseName, piece.baseCode, MadeItem::Set,
			(unsigned int)(std::max)(piece.level, 0)));
	itemList->Lock();
	choices.swap(read);
	itemList->Unlock();
}

void ItemForm::Load(const std::string& written) {
	Close();
	picked = naming = -1;
	wantFocus = false;
	item = ConditionRows::Read(written);
	shown = MadeItem::Read(item, LookUp);
	ConditionRows::Rows carried;
	carried.stats = MadeItem::StatsOf(item);
	has = ConditionRows::Write(carried);
	stats->Load(has);
	Show();
}

// Puts what the item is in the controls, each offering what the item can be.
void ItemForm::Show() {
	const ItemDescription::Base* base = ItemDescription::FindBase(shown.code);
	limits = MadeItem::LimitsOf(base);
	called = shown.code.empty() ? std::string() : ItemDescription::BaseName(shown.code);
	// What it was made with stays on offer, whatever the tables allow.
	const unsigned int most = (std::min)((std::max)(limits.sockets, shown.sockets),
		(unsigned int)IF_MOST_SOCKETS);
	if (most != socketsOffered) {
		socketsOffered = most;
		socketsBox->SetOptions(SocketLabels(most));
	}
	const unsigned int plainest = (std::min)(limits.plainest, shown.quality);
	if (plainest != qualityFirst) {
		qualityFirst = plainest;
		qualityBox->SetOptions(QualityLabels(plainest));
	}
	qualityIndex = shown.quality - qualityFirst;
	socketsIndex = shown.sockets;
	ethereal = shown.ethereal;
	identified = shown.identified;
	runeword = shown.runeword;
	if (!levelBox->IsFocused())
		WriteNumber(levelBox, (int)shown.level, (int)ItemSample::DefaultLevel);
}

Fields ItemForm::ReadControls() {
	Fields now = shown;
	now.quality = qualityFirst + qualityIndex;
	now.sockets = socketsIndex;
	now.level = (unsigned int)(std::max)(1,
		ReadNumber(levelBox, IF_LEVEL_DIGITS, (int)ItemSample::DefaultLevel));
	now.ethereal = ethereal;
	now.identified = identified;
	now.runeword = runeword;
	return now;
}

// What was changed can change what else the item is, as another quality does
// whether it is identified, so all of it is read again.
void ItemForm::Take(const Fields& now) {
	MadeItem::Write(item, shown, now);
	shown = MadeItem::Read(item, LookUp);
	Show();
}

bool ItemForm::Collect(std::string& written) {
	bool changed = false;
	if (picked >= 0 && picked < (int)choices.size()) {
		const Choice& choice = choices[picked];
		Take(MadeItem::Picked(shown, choice,
			MadeItem::LimitsOf(ItemDescription::FindBase(choice.code))));
		itemBox->SetFocused(false);
		naming = picked;
		changed = true;
	}
	picked = -1;

	const Fields now = ReadControls();
	if (!shown.code.empty() && now != shown) {
		Take(MadeItem::Within(now, limits));
		changed = true;
	}
	if (stats->Collect(has)) {
		item.stats = ConditionRows::Read(has).stats;
		changed = true;
	}
	if (changed)
		written = ConditionRows::Write(item);
	return changed;
}

bool ItemForm::TakeName(std::string& name) {
	if (naming < 0)
		return false;
	const Choice& choice = choices[naming];
	naming = -1;
	const bool anothers = std::any_of(choices.begin(), choices.end(),
		[&name](const Choice& each) { return !each.IsBase() && each.name == name; });
	const std::string wanted = choice.IsBase() ? std::string() : choice.name;
	if (name == wanted || !(name.empty() || anothers))
		return false;
	name = wanted;
	return true;
}

void ItemForm::Sync(const std::vector<ItemNames::Entry>& entries) {
	ReadChoices();
	ShowText(itemBox, called);
	const std::string typed = itemBox->GetText();
	notFound = itemBox->IsFocused() && typed != called && !choices.empty() &&
		!Trim(typed).empty() && MadeItem::Find(choices, typed, 1).empty();

	qualityBox->SetEnabled(limits.qualities);
	socketsBox->SetEnabled(socketsOffered > 0);
	etherealCheck->SetEnabled(limits.ethereal);
	// A plain item has nothing to identify, and only one can be made a runeword.
	const bool plain = shown.quality <= MadeItem::Superior;
	identifiedCheck->SetEnabled(!plain);
	runewordCheck->SetEnabled(runeword || (limits.sockets > 0 && plain &&
		shown.quality != MadeItem::Inferior));
	stats->Sync(entries);
}

unsigned int ItemForm::NaturalLabelWidth() const {
	return (std::max)(labelWidth, stats->NaturalLabelWidth());
}

std::string ItemForm::LayoutKey() const {
	return std::string(shown.code.empty() ? "-" : "i") + (notFound ? "n" : "-") + stats->LayoutKey();
}

void ItemForm::AddRows(unsigned int width) {
	for (const std::pair<Flexhook*, Texthook*>& each : labels)
		each.first->SetRule(each.second, Flexhook::Rule::Fixed((int)width));
	page->Add(itemRow);
	if (notFound)
		page->Add(noneRow);
	if (shown.code.empty())
		return;
	fields.Share(page->Width());
	page->Add(kindRow);
	page->Add(socketsRow);
	stats->AddRows(width);
}

void ItemForm::PlaceOverlays(bool shownNow) {
	if (shownNow && wantFocus && itemBox->IsActive()) {
		wantFocus = false;
		itemBox->SetFocused(true);
	}
	stats->PlaceOverlays(shownNow && !shown.code.empty());
}

void ItemForm::Close() {
	itemBox->SetFocused(false);
	levelBox->SetFocused(false);
	stats->Close();
}
