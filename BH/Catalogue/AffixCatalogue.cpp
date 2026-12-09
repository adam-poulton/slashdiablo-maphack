#include "AffixCatalogue.h"
#include <map>
#include <string>
#include <vector>
#include "../ItemDescription.h"
#include "../ItemRarity.h"
#include "../PropertyStats.h"
#include "../StatDescriptions.h"
#include "../StringUtil.h"
#include "../TableReader.h"

namespace AffixCatalogue {

const char* const PrefixKind = "prefix";
const char* const SuffixKind = "suffix";

// How many property entries an affix carries, and how many kinds of base it can
// name as the ones it rolls on and the ones it does not.
static const int kPropertyCount = 3;
static const int kTypeCount = 7;
static const int kExcludedTypeCount = 5;

// Read once and kept, since the stat index holds each source by address.
static std::vector<Catalogue::Source> prefixes;
static std::vector<Catalogue::Source> suffixes;
static bool loaded = false;

// What the player reads, out of the string table where there is an entry for
// it. The tables key an affix by the same word the English client shows, so a
// client whose strings we could not read still names it.
static std::string NameOf(const std::string& code) {
	std::string localized = StatDescriptions::GetString(code);
	return (localized.length() > 0) ? localized : code;
}

// The highest an affix level goes, whatever the item and the monster dropping
// it. A row asking for more is one the game holds and never rolls.
static const int kAffixLevelMost = 99;

// The kinds of base each wording of them comes to, kept while a table is read:
// the thousand rows of one word their kinds a few dozen ways between them.
typedef std::map<std::string, std::vector<std::string>> TypeNames;

static bool ReadRow(Table& table, int row, Catalogue::Source& source,
		TypeNames& known) {
	if (row < 0)
		return false;
	JSONObject* entry = table.entryAt(row);
	if (!entry)
		return false;

	source.code = Trim(entry->getString("Name"));
	if (source.code.length() == 0)
		return false;

	for (int n = 1; n <= kPropertyCount; n++) {
		std::string index = std::to_string(n);
		PropertyStats::Property property;
		property.code = ToLower(Trim(entry->getString("mod" + index + "code")));
		if (property.code.length() == 0)
			continue;
		property.param = Trim(entry->getString("mod" + index + "param"));
		property.min = atoi(entry->getString("mod" + index + "min").c_str());
		property.max = atoi(entry->getString("mod" + index + "max").c_str());
		source.properties.push_back(property);
	}
	// The dividers the file is padded out with grant nothing, which is what
	// leaves them out of the catalogue. An affix granting nothing would be one
	// the game rolls and the player could not tell it had.
	if (source.properties.empty())
		return false;

	source.name = NameOf(source.code);
	// The kinds of base an affix rolls on, down to the ones it does not: "Any
	// Armor, Ring, Amulet" or "Melee Weapon (not Wand, Orb)". The exclusions
	// are the tables' own way of carving a kind out of a broader one, so
	// leaving them off would say the affix rolls where it cannot.
	ItemDescription::ItemTypes types = ItemDescription::ReadTypes(*entry,
		kTypeCount, kExcludedTypeCount);
	source.itemType = types.text;
	auto names = known.find(types.text);
	if (names == known.end()) {
		names = known.insert(std::make_pair(types.text,
			ItemDescription::TypesWithin(types))).first;
	}
	source.itemTypeNames = names->second;
	source.itemTypesNamed = types.names;
	source.level = atoi(entry->getString("level").c_str());
	source.maxLevel = atoi(entry->getString("maxlevel").c_str());
	source.requiredLevel = atoi(entry->getString("levelreq").c_str());
	// The game passes a row over for a rare or a crafted item unless the table
	// marks it for them, so an unmarked row is one only a magic item carries.
	source.magicOnly = entry->getString("rare").compare("1") != 0;
	// Magic is the only quality an affix is drawn in on its own. It also goes
	// on rares and on crafted items, but there it shares the name with others
	// and none of them colours it.
	source.rarity = RarityMagic;
	// Which class can carry it, where the affix is one only a class rolls. A
	// note rather than part of what it rolls on, because the tables restrict a
	// class affix by the class and not by the kinds of base: several of them
	// roll on a charm anyone can pick up.
	std::string classOnly = StatDescriptions::GetClassOnly(
		ToLower(Trim(entry->getString("classspecific"))));
	if (classOnly.length() > 0)
		source.notes.push_back(classOnly);
	source.lines = PropertyStats::Lines(source.properties);

	return true;
}

bool ReadRow(Table& table, int row, Catalogue::Source& source) {
	TypeNames known;
	return ReadRow(table, row, source, known);
}

// Whether any row says anything in a column. A table without the column says
// nothing about what it would have decided, so it decides nothing.
static bool Carries(Table& table, const char* column) {
	for (int i = 0; i < table.size(); i++) {
		JSONObject* entry = table.entryAt(i);
		if (entry && Trim(entry->getString(column)).length() > 0)
			return true;
	}
	return false;
}

std::vector<Catalogue::Source> Read(Table& table) {
	// Only what the game rolls. Picking an affix, it passes over a row that is
	// not spawnable, a row whose frequency is zero, which is how the table
	// retires the affixes the expansion replaced, and a row asking for a level
	// no affix level reaches.
	const bool flagged = Carries(table, "spawnable");
	const bool weighted = Carries(table, "frequency");

	std::vector<Catalogue::Source> read;
	TypeNames known;
	for (int i = 0; i < table.size(); i++) {
		JSONObject* entry = table.entryAt(i);
		if (!entry)
			continue;
		if (flagged && entry->getString("spawnable").compare("1") != 0)
			continue;
		if (weighted && atoi(entry->getString("frequency").c_str()) <= 0)
			continue;
		if (atoi(entry->getString("level").c_str()) > kAffixLevelMost)
			continue;

		Catalogue::Source source;
		if (ReadRow(table, i, source, known))
			read.push_back(source);
	}
	return read;
}

// Nothing is kept until the string table text is in, so that a source is never
// remembered without the lines it words its properties into, nor without the
// name a player reads.
static void Load() {
	if (loaded)
		return;
	if (!StatDescriptions::IsInitialized())
		return;
	// Once the game says its tables are in, whatever they hold, so that a table
	// a realm has emptied leaves the catalogue loaded and empty rather than
	// waiting for rows that never come. Ahead of that, only when both tables
	// have rows and ItemTypes.txt does too, since an affix without it would be
	// kept for good saying nothing about what it rolls on.
	if (!Tables::isInitialized() && (Tables::MagicPrefix.size() == 0 ||
			Tables::MagicSuffix.size() == 0 || Tables::ItemTypes.size() == 0))
		return;

	prefixes = Read(Tables::MagicPrefix);
	suffixes = Read(Tables::MagicSuffix);

	loaded = true;
}

const std::vector<Catalogue::Source>& Prefixes() {
	Load();
	return prefixes;
}

const std::vector<Catalogue::Source>& Suffixes() {
	Load();
	return suffixes;
}

bool Loaded() {
	Load();
	return loaded;
}

}
