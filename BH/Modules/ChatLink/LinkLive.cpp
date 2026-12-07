#include "LinkLive.h"
#include <string>
#include <utility>
#include "LinkTables.h"
#include "../../D2Ptrs.h"
#include "../../D2Structs.h"
#include "../../Constants.h"
#include "../../StatDescriptions.h"
#include "../../TableReader.h"
#include "../Item/ItemDisplay.h"

using namespace ItemLink;

namespace {

// Stats with no descfunc that a tooltip line still reads: poison damage is
// worded with its duration, which is averaged over how many sources gave it.
const unsigned int StatPoisonLength = 59;
const unsigned int StatPoisonCount = 326;

const unsigned int StatThrowMinDamage = 159;
const unsigned int StatThrowMaxDamage = 160;

// The game's rare name ids number the suffixes from 1 and the prefixes after
// all of them.
const unsigned int RareSuffixBase = 1;

std::string Narrow(const wchar_t* text) {
	std::string out;
	if (!text)
		return out;
	int length = WideCharToMultiByte(CODE_PAGE, 0, text, -1, NULL, 0, "?", NULL);
	if (length <= 1)
		return out;
	out.resize(length - 1);
	WideCharToMultiByte(CODE_PAGE, 0, text, -1, &out[0], length, "?", NULL);
	return out;
}

// The first row of a table whose column holds a value, or -1.
int FindRow(Table& table, const char* column, const std::string& value) {
	for (int i = 0; i < table.size(); i++) {
		JSONObject* row = table.entryAt(i);
		if (row && row->getString(column) == value)
			return i;
	}
	return -1;
}

unsigned int AffixRow(Table& table, unsigned int id) {
	if (id == 0)
		return 0;
	AutoMagicTxt* affix = D2COMMON_GetItemMagicalMods((int)id);
	if (!affix)
		return 0;
	char name[sizeof(affix->szName) + 1] = { 0 };
	memcpy(name, affix->szName, sizeof(affix->szName));
	// Affixes of the same name read the same, so the first row of it names any
	// of them.
	int row = FindRow(table, "Name", name);
	return row < 0 ? 0 : (unsigned int)row + 1;
}

// Which runeword the item is, by the name the game gave it. Several rows can
// share a name; the one made of the runes in the item's sockets is the one it
// is.
int RunewordRow(UnitAny* item) {
	std::string name = Narrow(D2LANG_GetLocaleText(item->pItemData->wPrefix[0]));
	if (name.empty())
		return -1;

	std::string runes;
	if (item->pInventory) {
		for (UnitAny* child = item->pInventory->pFirstItem; child;
				child = child->pItemData->pNextInvItem) {
			ItemText* text = D2COMMON_GetItemText(child->dwTxtFileNo);
			if (text)
				runes += std::string(text->szCode, 3);
		}
	}

	int named = -1;
	Table& table = ::Tables::Runewords;
	for (int i = 0; i < table.size(); i++) {
		JSONObject* row = table.entryAt(i);
		if (!row)
			continue;
		std::string rowName = StatDescriptions::GetString(row->getString("Name"));
		if (rowName.empty())
			rowName = row->getString("Rune Name");
		if (rowName != name)
			continue;
		std::string rowRunes;
		for (int r = 1; r <= 6; r++) {
			std::string code = row->getString("Rune" + std::to_string(r));
			if (code.length() >= 3)
				rowRunes += code.substr(0, 3);
		}
		if (rowRunes == runes)
			return i;
		if (named < 0)
			named = i;
	}
	return named;
}

bool Shown(unsigned int stat) {
	if (stat == StatPoisonLength || stat == StatPoisonCount)
		return true;
	JSONObject* row = ::Tables::ItemStatCost.findEntry("ID", std::to_string(stat));
	return row && !row->getString("descfunc").empty();
}

// The item's stats added up by stat and sub index, in the order the lists hold
// them, which is the order the game words lines of equal priority in.
typedef std::vector<ItemLink::Stat> StatTotals;

void AddList(StatList* list, StatTotals& totals) {
	if (!list)
		return;
	::Stat copied[256];
	DWORD count = D2COMMON_CopyStatList(list, copied, 256);
	for (DWORD i = 0; i < count; i++) {
		if (!Shown(copied[i].wStatIndex))
			continue;
		unsigned int stat = copied[i].wStatIndex;
		unsigned int sub = copied[i].wSubIndex;
		size_t at = 0;
		while (at < totals.size() && !(totals[at].stat == stat && totals[at].param == sub))
			at++;
		if (at == totals.size())
			totals.push_back(ItemLink::Stat(stat, sub, 0));
		totals[at].value += (int)copied[i].dwStatValue;
	}
}

}	// namespace

namespace LinkLive {

unsigned int MagicPrefixRow(unsigned int id) {
	return AffixRow(::Tables::MagicPrefix, id);
}

unsigned int MagicSuffixRow(unsigned int id) {
	return AffixRow(::Tables::MagicSuffix, id);
}

bool Read(UnitAny* item, const LinkTables& tables, Link& link) {
	if (!item || item->dwType != UNIT_ITEM || !item->pItemData)
		return false;
	ItemText* text = D2COMMON_GetItemText(item->dwTxtFileNo);
	if (!text)
		return false;
	int base = tables.BaseIndex(std::string(text->szCode, strnlen(text->szCode, 3)));
	if (base < 0)
		return false;

	ItemData* data = item->pItemData;
	Link read;
	read.base = (unsigned int)base;
	read.quality = data->dwQuality;
	read.level = data->dwItemLevel > MaxLevel ? MaxLevel : data->dwItemLevel;
	read.requiredLevel = GetRequiredLevel(item);
	if (read.requiredLevel > MaxLevel)
		read.requiredLevel = MaxLevel;
	read.identified = (data->dwFlags & ITEM_IDENTIFIED) != 0;
	read.ethereal = (data->dwFlags & ITEM_ETHEREAL) != 0;
	unsigned int sockets = D2COMMON_GetUnitStat(item, STAT_SOCKETS, 0);
	read.sockets = sockets > MaxSockets ? MaxSockets : sockets;

	if (data->dwFlags & ITEM_RUNEWORD) {
		int row = RunewordRow(item);
		if (row >= 0) {
			read.runeword = true;
			read.runewordRow = (unsigned int)row;
		}
	}

	if (read.identified) {
		switch (read.quality) {
		case ITEM_QUALITY_INFERIOR:
			read.row = data->dwFileIndex;
			break;
		case ITEM_QUALITY_MAGIC:
			read.prefix = MagicPrefixRow(data->wPrefix[0]);
			read.suffix = MagicSuffixRow(data->wSuffix[0]);
			break;
		case ITEM_QUALITY_RARE:
		case ITEM_QUALITY_CRAFT: {
			unsigned int suffixes = (unsigned int)::Tables::RareSuffix.size();
			read.prefix = data->wRarePrefix - (suffixes + RareSuffixBase);
			read.suffix = data->wRareSuffix - RareSuffixBase;
			break;
		}
		case ITEM_QUALITY_SET:
		case ITEM_QUALITY_UNIQUE:
			read.row = data->dwFileIndex;
			break;
		default:
			break;
		}
	}

	if (data->dwFlags & ITEM_PERSONALIZED) {
		std::string name(data->personalizedName,
			strnlen(data->personalizedName, sizeof(data->personalizedName)));
		bool printable = name.length() <= MaxPersonalName;
		for (size_t i = 0; i < name.length() && printable; i++)
			printable = name[i] >= 0x20 && name[i] <= 0x7E;
		if (printable)
			read.personalName = name;
	}

	unsigned int shape = tables.Shape(read.base);
	if (shape & ShapeDefense)
		read.defense = D2COMMON_GetUnitStat(item, STAT_DEFENSE, 0);
	if (shape & ShapeOneHand) {
		read.damage[0][0] = D2COMMON_GetUnitStat(item, STAT_MINIMUMDAMAGE, 0);
		read.damage[0][1] = D2COMMON_GetUnitStat(item, STAT_MAXIMUMDAMAGE, 0);
	}
	if (shape & ShapeTwoHand) {
		read.damage[1][0] = D2COMMON_GetUnitStat(item, STAT_SECONDARYMINIMUMDAMAGE, 0);
		read.damage[1][1] = D2COMMON_GetUnitStat(item, STAT_SECONDARYMAXIMUMDAMAGE, 0);
	}
	if (shape & ShapeThrow) {
		read.damage[2][0] = D2COMMON_GetUnitStat(item, StatThrowMinDamage, 0);
		read.damage[2][1] = D2COMMON_GetUnitStat(item, StatThrowMaxDamage, 0);
	}
	if (shape & ShapeDurability) {
		read.durability = D2COMMON_GetUnitStat(item, STAT_DURABILITY, 0);
		read.maxDurability = D2COMMON_GetUnitStat(item, STAT_MAXDURABILITY, 0);
	}
	if (shape & ShapeQuantity)
		read.quantity = D2COMMON_GetUnitStat(item, STAT_AMMOQUANTITY, 0);

	// An unidentified item's properties are not the client's to know.
	if (read.identified) {
		StatTotals totals;
		AddList(D2COMMON_GetStatList(item, 0, 0x40), totals);
		if (read.runeword)
			AddList(D2COMMON_GetStatList(item, STATE_RUNEWORD, 0x40), totals);
		if (item->pInventory) {
			for (UnitAny* child = item->pInventory->pFirstItem; child;
					child = child->pItemData->pNextInvItem)
				AddList(D2COMMON_GetStatList(child, 0, 0x40), totals);
		}
		for (size_t i = 0; i < totals.size() && read.stats.size() < MaxStats; i++) {
			if (totals[i].value != 0)
				read.stats.push_back(totals[i]);
		}
	}

	if (Encode(read, tables).empty())
		return false;
	link = read;
	return true;
}

}	// namespace LinkLive
