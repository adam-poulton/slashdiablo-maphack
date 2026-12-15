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

	// What a box that keeps lines is given: each break as a line feed, however
	// it was copied, and a tab as a space.
	inline std::string PastedLines(const std::string& copied) {
		std::string pasted;
		for (size_t i = 0; i < copied.size(); i++) {
			const char c = copied[i];
			if (c == '\r' || c == '\n') {
				pasted += '\n';
				if (c == '\r' && i + 1 < copied.size() && copied[i + 1] == '\n')
					i++;
			} else if (c == '\t') {
				pasted += ' ';
			} else if ((unsigned char)c >= ' ' && c != 0x7F) {
				pasted += c;
			}
		}
		return pasted;
	}

	// The text of a box that keeps lines as the clipboard has it, with each break
	// as Windows writes one.
	inline std::string CopiedLines(const std::string& text) {
		std::string copied;
		for (char c : text) {
			if (c == '\n')
				copied += '\r';
			copied += c;
		}
		return copied;
	}
}
