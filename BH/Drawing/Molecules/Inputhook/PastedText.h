#pragma once

#include <string>

namespace Drawing {
	// What a box is given of the text on the clipboard. Its text is one line, so a
	// break in the middle of what was copied becomes a space, as a tab does, and one
	// at either end goes. Nothing else that cannot be printed comes across.
	inline std::string PastedText(const std::string& copied) {
		std::string pasted;
		bool gap = false;
		for (char c : copied) {
			if (c == '\r' || c == '\n' || c == '\t') {
				gap = !pasted.empty();
				continue;
			}
			if ((unsigned char)c < ' ' || c == 0x7F)
				continue;
			if (gap)
				pasted += ' ';
			gap = false;
			pasted += c;
		}
		return pasted;
	}
}
