#pragma once
#include <map>
#include <string>

// The text of a settings file, and changing the settings in it while leaving the
// rest of it, the comments and the layout, as the player wrote it.
namespace ConfigText {
	// The text with each key given set to its value. A key on no line is added at
	// the end, and one given no value has its line taken out. Where several lines
	// set one key the first is the one changed, as it is the one that is read.
	//
	// Lines end in a carriage return and a line feed, whatever they ended in.
	std::string Apply(const std::string& text, const std::map<std::string, std::string>& values);
}
