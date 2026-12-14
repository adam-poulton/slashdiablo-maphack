#pragma once
#include <algorithm>
#include <string>
#include <vector>

// A setting that is any number of a list of options (KindSet). Each option has a
// value, and the setting is kept as a line of text naming the values of the
// options chosen: "107, 131". A value no option has is kept as it is, since the
// options can be offered after the line is read, or not at all.
//
// Pure, so it can be tested without the game.
namespace Settings {
namespace Set {

// The values a line names, in its order, each once. What is not a number is
// passed over.
inline std::vector<unsigned int> Read(const std::string& text) {
	std::vector<unsigned int> values;
	size_t at = 0;
	while (at < text.length()) {
		if (text[at] < '0' || text[at] > '9') {
			at++;
			continue;
		}
		unsigned int value = 0;
		while (at < text.length() && text[at] >= '0' && text[at] <= '9')
			value = value * 10 + (unsigned int)(text[at++] - '0');
		if (std::find(values.begin(), values.end(), value) == values.end())
			values.push_back(value);
	}
	return values;
}

inline std::string Write(const std::vector<unsigned int>& values) {
	std::string text;
	for (unsigned int value : values)
		text += (text.empty() ? "" : ", ") + std::to_string(value);
	return text;
}

// The options a line chooses, by their place among the options, ascending.
inline std::vector<unsigned int> Chosen(const std::string& text,
		const std::vector<unsigned int>& optionValues) {
	const std::vector<unsigned int> values = Read(text);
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
		const std::vector<unsigned int>& optionValues) {
	std::vector<unsigned int> values;
	for (unsigned int place = 0; place < optionValues.size(); place++) {
		if (std::find(chosen.begin(), chosen.end(), place) != chosen.end())
			values.push_back(optionValues[place]);
	}
	for (unsigned int value : Read(before)) {
		if (std::find(optionValues.begin(), optionValues.end(), value) == optionValues.end())
			values.push_back(value);
	}
	return Write(values);
}

}
}
