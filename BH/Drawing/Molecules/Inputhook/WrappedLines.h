#pragma once

#include <string>
#include <vector>
#include "ShownRun.h"

namespace Drawing {
	// A text box's text broken into lines, where the box wraps.
	//
	// Every character is on a line, the spaces a line breaks at included, so that a
	// position in the text is a position on a line and back. The spaces a line ends
	// with may hang past the room, where there is nothing of them to see.
	struct TextLine {
		unsigned int from, length;

		unsigned int End() const { return from + length; };
	};

	// Breaks after a line break, which ends the line it is on and is never measured,
	// after a run of spaces where a line has one, and inside a word that is wider
	// than the room by itself. There is always a line, and each holds at least a
	// character but the last, which is empty after a text that ends in a break.
	inline std::vector<TextLine> WrapLines(const std::string& text, unsigned int room,
			const RunWidth& width) {
		std::vector<TextLine> lines;
		const unsigned int length = (unsigned int)text.size();
		unsigned int from = 0;
		while (from < length) {
			const size_t found = text.find('\n', from);
			const unsigned int limit = found == std::string::npos ? length : (unsigned int)found;
			unsigned int end = from + ShownLength(limit, from, room, width);
			if (end == from && from < limit)
				end = from + 1;
			while (end < limit && text[end] == ' ')
				end++;
			if (end < limit) {
				unsigned int after = end;
				while (after > from && text[after - 1] != ' ')
					after--;
				if (after > from)
					end = after;
			} else if (end < length) {
				end++;
			}
			lines.push_back({ from, end - from });
			from = end;
		}
		if (lines.empty() || text[length - 1] == '\n')
			lines.push_back({ length, 0 });
		return lines;
	}

	// The line a caret after `pos` characters stands on. Where one line ends and
	// the next starts it is at the start of the next, where typing would go.
	inline unsigned int LineOf(const std::vector<TextLine>& lines, unsigned int pos) {
		unsigned int line = 0;
		while (line + 1 < lines.size() && lines[line + 1].from <= pos)
			line++;
		return line;
	}

	// The last position on a line that a caret there is drawn at: its end, less the
	// character that would put it at the start of the next line.
	inline unsigned int LastStop(const std::vector<TextLine>& lines, unsigned int line) {
		const unsigned int end = lines[line].End();
		return line + 1 < lines.size() && lines[line].length > 0 ? end - 1 : end;
	}
}
