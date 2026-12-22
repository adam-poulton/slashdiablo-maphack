#pragma once
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

// A setting that is any number of a list of options (KindSet). Each option has a
// value, and the setting is kept as a line of text naming the values of the
// options chosen: "107, 131" or "rin, amu". A value is a word in lower case, and
// one no option has is kept, since the options can be offered after the line is
// read, or not at all.
//
// Pure, so it can be tested without the game.
namespace Settings {
namespace Set {

// The values a line names, in its order, each once and in lower case. They are
// apart by commas or spaces.
inline std::vector<std::string> Read(const std::string& text) {
	std::vector<std::string> values;
	std::string value;
	for (size_t at = 0; at <= text.length(); at++) {
		const unsigned char c = at < text.length() ? (unsigned char)text[at] : ',';
		if (c != ',' && !std::isspace(c)) {
			value += (char)std::tolower(c);
			continue;
		}
		if (!value.empty() && std::find(values.begin(), values.end(), value) == values.end())
			values.push_back(value);
		value.clear();
	}
	return values;
}

// The values of a line whose options are numbered. What is not a number is
// passed over.
inline std::vector<unsigned int> ReadNumbers(const std::string& text) {
	std::vector<unsigned int> numbers;
	for (const std::string& value : Read(text)) {
		if (value.length() <= 9 && std::all_of(value.begin(), value.end(),
				[](unsigned char c) { return std::isdigit(c) != 0; }))
			numbers.push_back((unsigned int)std::stoul(value));
	}
	return numbers;
}

inline std::string Write(const std::vector<std::string>& values) {
	std::string text;
	for (const std::string& value : values)
		text += (text.empty() ? "" : ", ") + value;
	return text;
}

// The options a line chooses, by their place among the options, ascending.
inline std::vector<unsigned int> Chosen(const std::string& text,
		const std::vector<std::string>& optionValues) {
	const std::vector<std::string> values = Read(text);
	std::vector<unsigned int> chosen;
	for (unsigned int place = 0; place < optionValues.size(); place++) {
		if (std::find(values.begin(), values.end(), optionValues[place]) != values.end())
			chosen.push_back(place);
	}
	return chosen;
}

// The line that chooses the options at the given places: their values in the
// order of the options, and then the values of the line before that no option
// has.
inline std::string Choose(const std::string& before, const std::vector<unsigned int>& chosen,
		const std::vector<std::string>& optionValues) {
	std::vector<std::string> values;
	for (unsigned int place = 0; place < optionValues.size(); place++) {
		if (std::find(chosen.begin(), chosen.end(), place) != chosen.end())
			values.push_back(optionValues[place]);
	}
	for (const std::string& value : Read(before)) {
		if (std::find(optionValues.begin(), optionValues.end(), value) == optionValues.end())
			values.push_back(value);
	}
	return Write(values);
}

}
}
