#include "LinkText.h"
#include "ItemLink.h"
#include <algorithm>

namespace LinkText {

// U+000E to U+001E less U+001B. The game's chat character handler (D2Client
// 0x70C40) acts on backspace, Enter and Esc (U+0008, U+000D, U+001B), and tab
// and line feed are typed by keys of their own. None of those is a
// placeholder, so each still reaches the game.
static const wchar_t Placeholders[Slots] = {
	0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15,
	0x16, 0x17, 0x18, 0x19, 0x1A, 0x1C, 0x1D, 0x1E,
};

unsigned int SlotOf(wchar_t placeholder) {
	for (unsigned int i = 0; i < Slots; i++) {
		if (Placeholders[i] == placeholder)
			return i;
	}
	return Slots;
}

bool IsPlaceholder(wchar_t c) {
	return SlotOf(c) < Slots;
}

wchar_t Placeholder(unsigned int slot) {
	return slot < Slots ? Placeholders[slot] : 0;
}

static const Slot* Filled(wchar_t c, const std::vector<Slot>& slots) {
	unsigned int slot = SlotOf(c);
	return (slot < slots.size() && slots[slot].used) ? &slots[slot] : NULL;
}

std::wstring Expand(const std::wstring& input, const std::vector<Slot>& slots) {
	std::wstring out;
	for (size_t i = 0; i < input.length(); i++) {
		if (!IsPlaceholder(input[i])) {
			out += input[i];
			continue;
		}
		const Slot* slot = Filled(input[i], slots);
		if (slot)
			out += std::wstring(slot->text.begin(), slot->text.end());
	}
	return out;
}

std::wstring Display(const std::wstring& input, const std::vector<Slot>& slots) {
	std::wstring out;
	for (size_t i = 0; i < input.length(); i++) {
		if (!IsPlaceholder(input[i])) {
			out += input[i];
			continue;
		}
		const Slot* slot = Filled(input[i], slots);
		if (slot)
			out += ColorCode(slot->color) + L"[" + slot->name + L"]" + ColorCode(L'0');
	}
	return out;
}

std::vector<Found> FindLinks(const std::wstring& text) {
	std::vector<Found> found;
	size_t i = 0;
	while (i < text.length()) {
		if (text[i] != (wchar_t)ItemLink::Opener) {
			i++;
			continue;
		}
		size_t end = i + 1;
		while (end < text.length() && end - i < ItemLink::MaxText &&
				ItemLink::IsSymbol((unsigned int)text[end]))
			end++;
		if (end < text.length() && text[end] == (wchar_t)ItemLink::Closer && end > i + 1) {
			Found link;
			link.start = i;
			link.length = end - i + 1;
			found.push_back(link);
			i = end + 1;
		} else {
			i = (end > i + 1) ? end : i + 1;
		}
	}
	return found;
}

Renamed Rename(const std::wstring& text, const std::vector<Named>& links, wchar_t base,
		bool restate, size_t limit) {
	Renamed out;
	size_t at = 0;
	for (size_t i = 0; i < links.size(); i++) {
		const Named& link = links[i];
		if (link.start < at || link.start + link.length > text.length())
			continue;
		std::wstring name = L"[";
		for (size_t c = 0; c < link.name.length(); c++) {
			name += link.name[c];
			if (restate && link.name[c] == L' ')
				name += ColorCode(link.color);
		}
		name += L"]";

		std::wstring before = text.substr(at, link.start - at);
		size_t after = text.length() - (link.start + link.length);
		if (out.text.length() + before.length() + name.length() + 6 + after > limit)
			continue;
		out.text += before;
		wchar_t previous = ColorAt(out.text, out.text.length(), base);
		out.text += ColorCode(link.color);
		Found span;
		span.start = out.text.length();
		span.length = name.length();
		out.spans.push_back(span);
		out.links.push_back(i);
		out.text += name + ColorCode(previous);
		at = link.start + link.length;
	}
	out.text += text.substr(at);
	return out;
}

bool LayLines(const std::wstring& text, const std::vector<std::wstring>& lines,
		bool truncated, std::vector<size_t>& starts) {
	starts.clear();
	size_t at = 0;
	for (size_t i = 0; i < lines.size(); i++) {
		if (i > 0) {
			while (at < text.length() && text[at] == L' ' &&
					text.compare(at, lines[i].length(), lines[i]) != 0)
				at++;
		}
		if (text.compare(at, lines[i].length(), lines[i]) != 0)
			return false;
		starts.push_back(at);
		at += lines[i].length();
	}
	if (truncated)
		return !lines.empty();
	while (at < text.length() && text[at] == L' ')
		at++;
	return at == text.length();
}

std::vector<Part> PartsInLine(const std::vector<Found>& spans, size_t lineStart,
		size_t lineLength) {
	std::vector<Part> parts;
	for (size_t i = 0; i < spans.size(); i++) {
		size_t first = (std::max)(spans[i].start, lineStart);
		size_t last = (std::min)(spans[i].start + spans[i].length, lineStart + lineLength);
		if (first >= last)
			continue;
		Part part;
		part.span = i;
		part.start = first - lineStart;
		part.length = last - first;
		parts.push_back(part);
	}
	return parts;
}

wchar_t ColorAt(const std::wstring& text, size_t position, wchar_t base) {
	wchar_t color = base;
	for (size_t i = 0; i + 2 < text.length() && i + 2 < position; i++) {
		if (text[i] == ColorMark && text[i + 1] == L'c')
			color = text[i + 2];
	}
	return color;
}

std::wstring ColorCode(wchar_t color) {
	std::wstring code;
	code += ColorMark;
	code += L'c';
	code += color;
	return code;
}

std::wstring RecolorAfterSpaces(const std::wstring& text, wchar_t base) {
	std::wstring out;
	wchar_t color = base;
	for (size_t i = 0; i < text.length(); i++) {
		out += text[i];
		if (text[i] == ColorMark && i + 2 < text.length() && text[i + 1] == L'c') {
			out += text[i + 1];
			out += text[i + 2];
			color = text[i + 2];
			i += 2;
			continue;
		}
		bool codeNext = i + 1 < text.length() && text[i + 1] == ColorMark;
		if (text[i] == L' ' && color != base && !codeNext && i + 1 < text.length())
			out += ColorCode(color);
	}
	return out;
}

wchar_t ColorChar(unsigned int color) {
	// The game numbers its colours 0 to 9 and goes on through ':' and ';'.
	return (wchar_t)(L'0' + color);
}

}
