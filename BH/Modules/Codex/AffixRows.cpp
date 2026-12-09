#include "AffixRows.h"
#include <algorithm>
#include <set>
#include <sstream>
#include "../../StringUtil.h"

namespace AffixRows {

const char* const KindNames[KindCount] = { "All", "Prefixes", "Suffixes" };

namespace {

// One field to a line, so that no word is found across two of them.
void AddField(std::string& key, const std::string& field) {
	if (field.empty())
		return;
	if (!key.empty())
		key += '\n';
	key += ToLower(field);
}

Row RowOf(const Catalogue::Source& source, bool prefix) {
	Row row;
	row.source = &source;
	row.prefix = prefix;
	AddField(row.search, source.name);
	AddField(row.search, prefix ? "prefix" : "suffix");
	for (const std::string& type : source.itemTypeNames)
		AddField(row.search, type);
	for (const std::string& line : source.lines)
		AddField(row.search, line);
	for (const std::string& note : source.notes)
		AddField(row.search, note);
	return row;
}

bool HasEvery(const std::string& key, const std::vector<std::string>& words) {
	for (const std::string& word : words) {
		if (key.find(word) == std::string::npos)
			return false;
	}
	return true;
}

bool ReachesAny(const Catalogue::Source& source, const std::vector<std::string>& types) {
	for (const std::string& type : types) {
		if (std::find(source.itemTypeNames.begin(), source.itemTypeNames.end(), type) !=
				source.itemTypeNames.end())
			return true;
	}
	return false;
}

}	// namespace

std::vector<std::string> BaseTypes(const std::vector<Row>& rows) {
	std::set<std::string> types;
	for (const Row& row : rows)
		types.insert(row.source->itemTypesNamed.begin(), row.source->itemTypesNamed.end());
	return std::vector<std::string>(types.begin(), types.end());
}

std::vector<Row> Every(const std::vector<Catalogue::Source>& prefixes,
		const std::vector<Catalogue::Source>& suffixes) {
	std::vector<Row> rows;
	rows.reserve(prefixes.size() + suffixes.size());
	for (const Catalogue::Source& source : prefixes)
		rows.push_back(RowOf(source, true));
	for (const Catalogue::Source& source : suffixes)
		rows.push_back(RowOf(source, false));
	return rows;
}

std::vector<unsigned int> Matching(const std::vector<Row>& rows, unsigned int kind,
		const std::string& search, const std::vector<std::string>& types) {
	std::vector<std::string> words;
	std::istringstream typed(search);
	for (std::string word; typed >> word;)
		words.push_back(word);

	std::vector<unsigned int> matching;
	for (unsigned int place = 0; place < rows.size(); place++) {
		const Row& row = rows[place];
		if ((kind == Prefixes && !row.prefix) || (kind == Suffixes && row.prefix))
			continue;
		if (!types.empty() && !ReachesAny(*row.source, types))
			continue;
		if (HasEvery(row.search, words))
			matching.push_back(place);
	}
	return matching;
}

std::string LevelText(const Catalogue::Source& source) {
	if (source.maxLevel > 0)
		return std::to_string(source.level) + "-" + std::to_string(source.maxLevel);
	return std::to_string(source.level);
}

}
