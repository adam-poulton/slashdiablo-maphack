#pragma once
#include <string>
#include <vector>

/*
 * Chat text with links in it, on the way out and on the way in.
 *
 * While a message is typed, each link in it is one placeholder character in
 * the game's input buffer, so that one backspace takes the whole link away.
 * The placeholders are sixteen control characters, each standing for one
 * slot, and none of them one the game's chat box acts on. The input line is
 * drawn from a display copy in which each placeholder reads as the item's name
 * in its colour, and the text sent is the expanded copy, in which each reads
 * as the link itself.
 *
 * On the way in, a link is "{" + symbols + "}" anywhere in a line; the caller
 * decodes each candidate and keeps those that read.
 *
 * Colour codes are the game's: U+00FF 'c' and one character naming the colour.
 *
 * Pure, so the tests reach every rule here with no game.
 */
namespace LinkText {

	const unsigned int Slots = 16;

	// The game's colour code prefix, U+00FF 'c'.
	const wchar_t ColorMark = 0xFF;

	bool IsPlaceholder(wchar_t c);
	wchar_t Placeholder(unsigned int slot);

	// The slot a placeholder stands for, or Slots for any other character.
	unsigned int SlotOf(wchar_t placeholder);

	// What a slot holds: the link as sent, and its name and colour code as
	// drawn.
	struct Slot {
		std::string text;
		std::wstring name;
		wchar_t color;
		bool used;

		Slot() : color(L'0'), used(false) {};
	};

	// The message as sent: each placeholder replaced by its link. A placeholder
	// whose slot is empty is dropped.
	std::wstring Expand(const std::wstring& input, const std::vector<Slot>& slots);

	// The message as the input line draws it: each placeholder replaced by its
	// name in brackets, in its colour, and the text after it back in white.
	std::wstring Display(const std::wstring& input, const std::vector<Slot>& slots);

	// Where a candidate link sits in a line, in characters, braces included.
	struct Found {
		size_t start;
		size_t length;
	};

	// Every run of "{" + symbols + "}" in a line that is no longer than a chat
	// message can be, in order and without overlap.
	std::vector<Found> FindLinks(const std::wstring& text);

	// A link that read: where it sits in the text, and the name and colour code
	// it is drawn as.
	struct Named {
		size_t start;
		size_t length;
		std::wstring name;
		wchar_t color;
	};

	// A line with its links written as names, and where each name sits in it,
	// brackets included, with the index of the link it stands for.
	struct Renamed {
		std::wstring text;
		std::vector<Found> spans;
		std::vector<size_t> links;
	};

	// The text with each link, given in order, written as its name in brackets
	// in its colour, and the colour that was in force before it after it. base
	// is the colour the line is drawn in. With restate, the name's colour is
	// written again after each space in it, for a wrap that starts each line in
	// the line's own colour. A name that would take the text past limit
	// characters leaves its link as it was.
	Renamed Rename(const std::wstring& text, const std::vector<Named>& links, wchar_t base,
		bool restate, size_t limit);

	// Where each wrapped line of a printed message starts in the text it was
	// printed from. Each line must follow the one before, past at most the
	// spaces a wrap drops at a break, and the lines must cover the whole text,
	// unless truncated says the game kept only the first of them. False when
	// the lines are not that text, which makes them another message's.
	bool LayLines(const std::wstring& text, const std::vector<std::wstring>& lines,
		bool truncated, std::vector<size_t>& starts);

	// The part of a span of text that falls in a drawn line, in the line's own
	// characters.
	struct Part {
		size_t span;
		size_t start;
		size_t length;
	};

	// The parts of each span that a line starting at lineStart in its
	// message, lineLength characters long, holds.
	std::vector<Part> PartsInLine(const std::vector<Found>& spans, size_t lineStart,
		size_t lineLength);

	// The colour code character in force at a position: the last colour code
	// before it, or the given base where there is none.
	wchar_t ColorAt(const std::wstring& text, size_t position, wchar_t base);

	// A colour code, U+00FF 'c' and the colour's character.
	std::wstring ColorCode(wchar_t color);

	// The text with the colour in force written again after each space where
	// it is not the base. D2Win's wrap breaks only after a space and starts
	// each line in the colour the text is drawn in, so this is how a coloured
	// run keeps its colour on every line it wraps onto.
	std::wstring RecolorAfterSpaces(const std::wstring& text, wchar_t base);

	// The character naming a colour index, as the game's colour codes write it.
	wchar_t ColorChar(unsigned int color);
}
