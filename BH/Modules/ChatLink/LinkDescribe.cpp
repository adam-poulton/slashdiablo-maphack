#include "LinkDescribe.h"
#include "LinkTables.h"
#include "StatOrder.h"
#include <algorithm>
#include <climits>
#include <cstdlib>
#include "../../Catalogue/SetCatalogue.h"
#include "../../Catalogue/UniqueCatalogue.h"
#include "../../ItemDescription.h"
#include "../../ItemRarity.h"
#include "../../StatDescriptions.h"
#include "../../StringUtil.h"
#include "../../TableReader.h"

using namespace ItemLink;
using Drawing::TooltipLine;

namespace {

const unsigned int StatRequirementPercent = 91;

// What the game adds to a blunt weapon's damage against the undead, which it
// lists as one of the weapon's lines.
const int BluntUndead = 50;

// LowQualityItems.txt's rows, which is what an inferior item's kind indexes.
const char* const kLowQualityKeys[LowQualityKinds] = {
	"Crude", "Cracked", "Damaged", "Low Quality"
};

// The game words this line by a string index whose key the tables leave
// blank, so no key can find it.
const char* const kEthereal = "Ethereal (Cannot be Repaired)";

std::string Text(const std::string& key, const std::string& fallback) {
	std::string text = StatDescriptions::GetString(key);
	return text.length() > 0 ? text : fallback;
}

// The string a table row keys its name by, worded.
std::string RowName(Table& table, unsigned int row, const char* column) {
	JSONObject* entry = table.entryAt((int)row);
	if (!entry)
		return "";
	std::string key = Trim(entry->getString(column));
	return Text(key, key);
}

const Catalogue::Source* FindPiece(const std::vector<Catalogue::Source>& sources,
		unsigned int row) {
	for (size_t i = 0; i < sources.size(); i++) {
		if (sources[i].fileIndex == (int)row)
			return &sources[i];
	}
	return NULL;
}

// Each stat id's place in the order the game describes stats in. A stat with
// no descfunc has no place, and sorts after every one that has.
std::vector<unsigned int> WalkRanks() {
	std::vector<unsigned int> walk = LinkDescribe::StatWalk();
	std::vector<unsigned int> ranks;
	for (size_t i = 0; i < walk.size(); i++) {
		if (walk[i] >= ranks.size())
			ranks.resize(walk[i] + 1, (unsigned int)-1);
		ranks[walk[i]] = (unsigned int)i;
	}
	return ranks;
}

// A link's stats in the order the tooltip lists them, top first: the game's
// walk, each stat's sub indexes lowest first, read back to front.
std::vector<StatDescriptions::Entry> ShownOrder(const Link& link) {
	std::vector<unsigned int> ranks = WalkRanks();
	std::vector<ItemLink::Stat> stats(link.stats);
	std::stable_sort(stats.begin(), stats.end(),
			[&ranks](const ItemLink::Stat& a, const ItemLink::Stat& b) {
		unsigned int ra = a.stat < ranks.size() ? ranks[a.stat] : (unsigned int)-1;
		unsigned int rb = b.stat < ranks.size() ? ranks[b.stat] : (unsigned int)-1;
		if (ra != rb)
			return ra < rb;
		return a.param < b.param;
	});
	std::vector<StatDescriptions::Entry> entries;
	for (size_t i = stats.size(); i-- > 0; )
		entries.push_back(StatDescriptions::Entry(stats[i].stat, stats[i].param, stats[i].value));
	return entries;
}

std::string UniqueName(unsigned int row) {
	const Catalogue::Source* source = FindPiece(UniqueCatalogue::Sources(), row);
	return source ? source->name : RowName(::Tables::UniqueItems, row, "index");
}

std::string SetItemName(unsigned int row) {
	const Catalogue::Source* source = FindPiece(SetCatalogue::Pieces(), row);
	return source ? source->name : RowName(::Tables::SetItems, row, "index");
}

std::string RunewordName(unsigned int row) {
	std::string name = RowName(::Tables::Runewords, row, "Name");
	return name.length() > 0 ? name : RowName(::Tables::Runewords, row, "Rune Name");
}

// "'TalThulOrtAmn'", the runes a runeword is made of as the game lists them
// under its name.
std::string RuneString(unsigned int row) {
	JSONObject* entry = ::Tables::Runewords.entryAt((int)row);
	if (!entry)
		return "";
	const std::string suffix = " Rune";
	std::string runes;
	for (int n = 1; n <= 6; n++) {
		std::string code = Trim(entry->getString("Rune" + std::to_string(n)));
		if (code.empty())
			continue;
		std::string name = ItemDescription::BaseName(code);
		if (name.length() > suffix.length() &&
				name.compare(name.length() - suffix.length(), suffix.length(), suffix) == 0)
			name.erase(name.length() - suffix.length());
		runes += name;
	}
	return runes.empty() ? "" : "'" + runes + "'";
}

// A format string with its first placeholder given a value.
std::string ReplaceText(const std::string& format, const char* placeholder,
		const std::string& value) {
	size_t at = format.find(placeholder);
	if (at == std::string::npos)
		return format;
	return format.substr(0, at) + value + format.substr(at + strlen(placeholder));
}

std::string JoinWords(const std::string& a, const std::string& b) {
	if (a.empty())
		return b;
	if (b.empty())
		return a;
	return a + " " + b;
}

// The name the item's quality gives it, before a personalised name goes in
// front, and whether the base is named again on a line of its own under it.
std::string QualityName(const Link& link, const std::string& base, bool& baseLine) {
	baseLine = false;
	if (link.runeword) {
		baseLine = true;
		return RunewordName(link.runewordRow);
	}
	if (!link.identified)
		return base;
	switch (link.quality) {
	case ITEM_QUALITY_INFERIOR:
		if (link.row >= LowQualityKinds)
			return base;
		return JoinWords(Text(kLowQualityKeys[link.row], kLowQualityKeys[link.row]), base);
	case ITEM_QUALITY_SUPERIOR:
		return JoinWords(Text("Hiquality", "Superior"), base);
	case ITEM_QUALITY_MAGIC:
		return JoinWords(JoinWords(
			link.prefix ? RowName(::Tables::MagicPrefix, link.prefix - 1, "Name") : "", base),
			link.suffix ? RowName(::Tables::MagicSuffix, link.suffix - 1, "Name") : "");
	case ITEM_QUALITY_RARE:
	case ITEM_QUALITY_CRAFT:
		baseLine = true;
		return JoinWords(RowName(::Tables::RarePrefix, link.prefix, "name"),
			RowName(::Tables::RareSuffix, link.suffix, "name"));
	case ITEM_QUALITY_SET:
		baseLine = true;
		return SetItemName(link.row);
	case ITEM_QUALITY_UNIQUE:
		baseLine = true;
		return UniqueName(link.row);
	default:
		return base;
	}
}

std::string FullName(const Link& link, const LinkTables& tables, bool& baseLine,
		std::string& base) {
	base = ItemDescription::BaseName(tables.BaseCode(link.base));
	std::string name = QualityName(link, base, baseLine);
	if (!link.personalName.empty()) {
		std::string owner = StatDescriptions::GetString("PlayerNameOnItemstring");
		owner = owner.empty() ? link.personalName + "'s" :
			ReplaceText(owner, "%s", link.personalName);
		name = owner + " " + name;
	}
	return name;
}

long long StatValue(const Link& link, unsigned int stat) {
	long long value = 0;
	for (size_t i = 0; i < link.stats.size(); i++) {
		if (link.stats[i].stat == stat)
			value += link.stats[i].value;
	}
	return value;
}

bool HasStat(const Link& link, unsigned int stat) {
	for (size_t i = 0; i < link.stats.size(); i++) {
		if (link.stats[i].stat == stat)
			return true;
	}
	return false;
}

// A requirement under the item's requirement modifier, which the game adds on
// as a share truncated toward zero, less what being ethereal takes off.
int Requirement(int base, long long percent, bool ethereal) {
	if (base <= 0)
		return 0;
	if (percent < -100)
		percent = -100;
	long long value = base + base * percent / 100;
	if (ethereal)
		value -= 10;
	if (value > INT_MAX)
		return INT_MAX;
	return value > 0 ? (int)value : 0;
}

// Whether an ItemTypes.txt code is a kind of another, through its Equiv
// columns.
bool IsType(const std::string& code, const std::string& kind, int depth = 0) {
	if (code.empty() || depth > 8)
		return false;
	if (code == kind)
		return true;
	JSONObject* row = ::Tables::ItemTypes.findEntry("Code", code);
	return row && (IsType(Trim(row->getString("Equiv1")), kind, depth + 1) ||
		IsType(Trim(row->getString("Equiv2")), kind, depth + 1));
}

std::string RangeText(unsigned int low, unsigned int high) {
	if (high <= low)
		return std::to_string(low);
	return std::to_string(low) + " " + Text("ItemStast1k", "to") + " " + std::to_string(high);
}

}	// namespace

namespace LinkDescribe {

std::vector<unsigned int> StatWalk() {
	std::vector<StatOrder::Row> rows;
	for (int i = 0; i < ::Tables::ItemStatCost.size(); i++) {
		JSONObject* entry = ::Tables::ItemStatCost.entryAt(i);
		if (!entry || atoi(entry->getString("descfunc").c_str()) == 0)
			continue;
		StatOrder::Row row;
		row.stat = (unsigned int)atoi(entry->getString("ID").c_str());
		row.priority = (short)atoi(entry->getString("descpriority").c_str());
		rows.push_back(row);
	}
	return StatOrder::Walk(rows);
}

std::string Name(const Link& link, const LinkTables& tables) {
	bool baseLine = false;
	std::string base;
	return FullName(link, tables, baseLine, base);
}

TextColor Color(const Link& link) {
	if (link.runeword)
		return RarityColor(RarityRuneword);
	if ((link.quality == ITEM_QUALITY_NORMAL || link.quality == ITEM_QUALITY_SUPERIOR) &&
			(link.sockets > 0 || link.ethereal))
		return Grey;
	return RarityColor(RarityFromQuality(link.quality));
}

std::vector<TooltipLine> Tooltip(const Link& link, const LinkTables& tables) {
	bool baseLine = false;
	std::string base;
	std::string name = FullName(link, tables, baseLine, base);
	TextColor color = Color(link);

	ItemDescription::Description item;
	item.AddTitle(name, color);
	if (baseLine)
		item.AddTitle(base, link.runeword ? Grey : color);
	if (link.runeword)
		item.AddTitle(RuneString(link.runewordRow), color);

	unsigned int shape = tables.Shape(link.base);
	const char* damageKeys[3][2] = {
		{ "ItemStats1l", "One-Hand Damage:" },
		{ "ItemStats1m", "Two-Hand Damage:" },
		{ "ItemStats1n", "Throw Damage:" }
	};
	const unsigned int damageShapes[3] = { ShapeOneHand, ShapeTwoHand, ShapeThrow };
	const int damageOrder[3] = { 2, 0, 1 };
	for (int n = 0; n < 3; n++) {
		int i = damageOrder[n];
		if (shape & damageShapes[i]) {
			item.attributes.push_back(Text(damageKeys[i][0], damageKeys[i][1]) + " " +
				RangeText(link.damage[i][0], link.damage[i][1]));
		}
	}
	if (shape & ShapeDefense)
		item.attributes.push_back(Text("ItemStats1h", "Defense:") + " " +
			std::to_string(link.defense));
	if (shape & ShapeQuantity)
		item.attributes.push_back(Text("ItemStats1i", "Quantity:") + " " +
			std::to_string(link.quantity));
	if ((shape & ShapeDurability) && link.maxDurability > 0 &&
			!HasStat(link, STAT_INDESTRUCTIBLE)) {
		item.attributes.push_back(Text("ItemStats1d", "Durability:") + " " +
			std::to_string(link.durability) + " " + Text("ItemStats1j", "of") + " " +
			std::to_string(link.maxDurability));
	}

	const ItemDescription::Base* found = ItemDescription::FindBase(tables.BaseCode(link.base));
	if (found) {
		long long percent = StatValue(link, StatRequirementPercent);
		int strength = Requirement(found->requirements.strength.low, percent, link.ethereal);
		int dexterity = Requirement(found->requirements.dexterity.low, percent, link.ethereal);
		item.requirements.strength = ItemDescription::Range(strength, strength);
		item.requirements.dexterity = ItemDescription::Range(dexterity, dexterity);
	}
	item.requirements.level = (int)link.requiredLevel;

	if (!link.identified) {
		item.AddStats({ Text("ItemStats1b", "Unidentified") }, Red);
	} else {
		std::vector<StatDescriptions::Entry> entries = ShownOrder(link);
		std::vector<StatDescriptions::Stat> stats;
		StatDescriptions::CollectEntries(entries, stats);
		std::vector<std::string> lines = StatDescriptions::BuildLines(stats);

		if (found && IsType(found->type, "blun")) {
			lines.push_back("+" + std::to_string(BluntUndead) + "% " +
				Text("strMaceSpecialDamage", "Damage to Undead"));
		}

		std::string made;
		if (link.ethereal)
			made = kEthereal;
		if (link.sockets > 0) {
			std::string sockets = Text("Socketable", "Socketed") + " (" +
				std::to_string(link.sockets) + ")";
			made = made.empty() ? sockets : made + ", " + sockets;
		}
		if (!made.empty())
			lines.push_back(made);
		item.AddStats(lines, Blue);
	}

	if (link.identified && link.quality == ITEM_QUALITY_SET) {
		const Catalogue::Source* piece = FindPiece(SetCatalogue::Pieces(), link.row);
		if (piece) {
			item.AddStats(piece->partialLines, color);
			const Catalogue::Source* set = SetCatalogue::FindBonus(piece->setCode);
			if (set) {
				item.AddSection(set->name, Gold, std::vector<std::string>(), color, true);
				item.AddSection("Partial Set Bonus", Gold, set->partialLines, color);
				item.AddSection("Complete Set Bonus", Gold, set->lines, color);
			}
		}
	}
	return ItemDescription::Build(item);
}

}	// namespace LinkDescribe
