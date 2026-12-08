#include "doctest.h"
#include <string>
#include <vector>
#include "Modules/ChatLink/LinkText.h"

/*
 * Chat text with links in it: the placeholders a typed message holds, what it
 * reads as and is sent as, and where links sit in a printed line.
 */

using LinkText::Slot;

namespace {

std::vector<Slot> TwoSlots() {
	std::vector<Slot> slots(LinkText::Slots);
	slots[0].text = "{abc}";
	slots[0].name = L"Shako";
	slots[0].color = L'4';
	slots[0].used = true;
	slots[3].text = "{xyz}";
	slots[3].name = L"Ring";
	slots[3].color = L'3';
	slots[3].used = true;
	return slots;
}

std::wstring Code(wchar_t color) {
	return LinkText::ColorCode(color);
}

}	// namespace

TEST_CASE("placeholders are sixteen distinct control characters") {
	for (unsigned int slot = 0; slot < LinkText::Slots; slot++) {
		wchar_t c = LinkText::Placeholder(slot);
		CHECK(c < 0x20);
		CHECK(LinkText::IsPlaceholder(c));
		CHECK(LinkText::SlotOf(c) == slot);
	}
	CHECK(LinkText::Placeholder(LinkText::Slots) == 0);
}

TEST_CASE("no placeholder is a character the game's chat box acts on") {
	const wchar_t used[] = { 0x00, 0x08, 0x09, 0x0A, 0x0D, 0x1B, 0x1F, 0x20 };
	for (size_t i = 0; i < sizeof(used) / sizeof(used[0]); i++) {
		CHECK_FALSE(LinkText::IsPlaceholder(used[i]));
		CHECK(LinkText::SlotOf(used[i]) == LinkText::Slots);
	}
}

TEST_CASE("a typed message expands to its links and displays their names") {
	std::vector<Slot> slots = TwoSlots();
	std::wstring typed = L"wts ";
	typed += LinkText::Placeholder(0);
	typed += L" and ";
	typed += LinkText::Placeholder(3);

	CHECK(LinkText::Expand(typed, slots) == L"wts {abc} and {xyz}");
	CHECK(LinkText::Display(typed, slots) ==
		L"wts " + Code(L'4') + L"[Shako]" + Code(L'0') + L" and " +
		Code(L'3') + L"[Ring]" + Code(L'0'));
}

TEST_CASE("a placeholder with nothing in its slot is dropped") {
	std::vector<Slot> slots = TwoSlots();
	std::wstring typed = L"a";
	typed += LinkText::Placeholder(5);
	typed += L"b";
	CHECK(LinkText::Expand(typed, slots) == L"ab");
	CHECK(LinkText::Display(typed, slots) == L"ab");
}

TEST_CASE("links are found anywhere in a line, braces included") {
	std::vector<LinkText::Found> found =
		LinkText::FindLinks(L"Tester: look {ab!c} and {x}{y}");
	REQUIRE(found.size() == 3);
	CHECK(found[0].start == 13);
	CHECK(found[0].length == 6);
	CHECK(found[1].start == 24);
	CHECK(found[1].length == 3);
	CHECK(found[2].start == 27);
}

TEST_CASE("what is not a link is not found") {
	CHECK(LinkText::FindLinks(L"{}").empty());
	CHECK(LinkText::FindLinks(L"{a b}").empty());
	CHECK(LinkText::FindLinks(L"{abc").empty());
	CHECK(LinkText::FindLinks(L"abc}").empty());
	CHECK(LinkText::FindLinks(L"{a%b}").empty());
	CHECK(LinkText::FindLinks(L"{{a}").size() == 1);
	CHECK(LinkText::FindLinks(std::wstring(300, L'a') + L"}").empty());
	std::wstring longest = L"{" + std::wstring(300, L'a') + L"}";
	CHECK(LinkText::FindLinks(longest).empty());
}

TEST_CASE("the colour in force is the last code before a position") {
	std::wstring text = L"ab" + Code(L'4') + L"cd" + Code(L'0') + L"ef";
	CHECK(LinkText::ColorAt(text, 0, L'2') == L'2');
	CHECK(LinkText::ColorAt(text, 4, L'2') == L'2');
	CHECK(LinkText::ColorAt(text, 5, L'2') == L'4');
	CHECK(LinkText::ColorAt(text, 7, L'2') == L'4');
	CHECK(LinkText::ColorAt(text, 10, L'2') == L'0');
	CHECK(LinkText::ColorAt(text, 1000, L'2') == L'0');
}

namespace {

std::vector<std::wstring> Lines(const wchar_t* a, const wchar_t* b = NULL,
		const wchar_t* c = NULL) {
	std::vector<std::wstring> lines;
	lines.push_back(a);
	if (b)
		lines.push_back(b);
	if (c)
		lines.push_back(c);
	return lines;
}

}	// namespace

TEST_CASE("a message's wrapped lines are laid where they sit in its text") {
	std::vector<size_t> starts;
	REQUIRE(LinkText::LayLines(L"look [Enigma] here", Lines(L"look [Eni", L"gma] here"),
		false, starts));
	REQUIRE(starts.size() == 2);
	CHECK(starts[0] == 0);
	CHECK(starts[1] == 9);
}

TEST_CASE("a space the wrap dropped at a break is stepped over") {
	std::vector<size_t> starts;
	REQUIRE(LinkText::LayLines(L"look at [Enigma] here", Lines(L"look at", L"[Enigma] here"),
		false, starts));
	CHECK(starts[1] == 8);
}

TEST_CASE("lines that are only part of a message are not that message") {
	std::vector<size_t> starts;
	// A short line that occurs inside a link message, and a message that is the
	// link message's first part, are both someone else's.
	CHECK_FALSE(LinkText::LayLines(L"look [Enigma] here", Lines(L"a"), false, starts));
	CHECK_FALSE(LinkText::LayLines(L"look [Enigma] here", Lines(L"look"), false, starts));
	CHECK_FALSE(LinkText::LayLines(L"look [Enigma] here", Lines(L"ma] here"), false, starts));
	CHECK_FALSE(LinkText::LayLines(L"look [Enigma] here",
		Lines(L"look [Enigma] here", L"and more"), false, starts));
	CHECK_FALSE(LinkText::LayLines(L"look", Lines(L"look [Enigma] here"), false, starts));
}

TEST_CASE("a message the game cut at six lines matches its first lines") {
	std::vector<size_t> starts;
	CHECK(LinkText::LayLines(L"one two three", Lines(L"one", L"two"), true, starts));
	CHECK_FALSE(LinkText::LayLines(L"one two three", Lines(L"one", L"two"), false, starts));
	CHECK_FALSE(LinkText::LayLines(L"one two three", std::vector<std::wstring>(), true, starts));
}

TEST_CASE("a span is cut to the part of it a line holds") {
	std::vector<LinkText::Found> spans(2);
	spans[0].start = 5;
	spans[0].length = 8;
	spans[1].start = 20;
	spans[1].length = 4;

	std::vector<LinkText::Part> first = LinkText::PartsInLine(spans, 0, 9);
	REQUIRE(first.size() == 1);
	CHECK(first[0].span == 0);
	CHECK(first[0].start == 5);
	CHECK(first[0].length == 4);

	std::vector<LinkText::Part> second = LinkText::PartsInLine(spans, 9, 14);
	REQUIRE(second.size() == 2);
	CHECK(second[0].start == 0);
	CHECK(second[0].length == 4);
	CHECK(second[1].span == 1);
	CHECK(second[1].start == 11);
	CHECK(second[1].length == 3);

	CHECK(LinkText::PartsInLine(spans, 13, 7).empty());
}

TEST_CASE("a coloured run is coloured again after each of its spaces") {
	std::wstring in = L"look \xFF" L"c3[Small Charm of Luck]\xFF" L"c0 here";
	std::wstring want = L"look \xFF" L"c3[Small \xFF" L"c3" L"Charm \xFF" L"c3of \xFF" L"c3Luck]\xFF" L"c0 here";
	CHECK(LinkText::RecolorAfterSpaces(in, L'0') == want);
}

TEST_CASE("text in the base colour, and a space before a colour code, are left as they are") {
	std::wstring plain = L"no colour here at all";
	CHECK(LinkText::RecolorAfterSpaces(plain, L'0') == plain);
	std::wstring code = L"\xFF" L"c3a \xFF" L"c0b c";
	CHECK(LinkText::RecolorAfterSpaces(code, L'0') == code);
	std::wstring trailing = L"\xFF" L"c3a ";
	CHECK(LinkText::RecolorAfterSpaces(trailing, L'0') == trailing);
	std::wstring cut = L"a \xFF" L"c";
	CHECK(LinkText::RecolorAfterSpaces(cut, L'0') == cut);
}

namespace {

LinkText::Named Name(size_t start, size_t length, const wchar_t* name, wchar_t color) {
	LinkText::Named named;
	named.start = start;
	named.length = length;
	named.name = name;
	named.color = color;
	return named;
}

}	// namespace

TEST_CASE("links are renamed in their colours, with the base colour after each") {
	std::vector<LinkText::Named> links = { Name(2, 3, L"Ring", L'3'), Name(8, 3, L"Shako", L'4') };
	LinkText::Renamed out = LinkText::Rename(L"a {x} b {y}", links, L'0', false,
		std::wstring::npos);
	CHECK(out.text == L"a " + Code(L'3') + L"[Ring]" + Code(L'0') + L" b " + Code(L'4') +
		L"[Shako]" + Code(L'0'));
	REQUIRE(out.spans.size() == 2);
	CHECK(out.spans[0].start == 5);
	CHECK(out.spans[0].length == 6);
	CHECK(out.spans[1].start == 20);
	CHECK(out.spans[1].length == 7);
	CHECK(out.links == std::vector<size_t>{ 0, 1 });
}

TEST_CASE("a renamed link gives back the colour that was in force before it") {
	std::vector<LinkText::Named> links = { Name(6, 3, L"Ring", L'3') };
	LinkText::Renamed out = LinkText::Rename(Code(L'1') + L"hi {x} there", links, L'0', false,
		std::wstring::npos);
	CHECK(out.text == Code(L'1') + L"hi " + Code(L'3') + L"[Ring]" + Code(L'1') + L" there");
}

TEST_CASE("restating writes a name's colour again after each space in it") {
	std::vector<LinkText::Named> links = { Name(0, 3, L"Small Charm of Luck", L'3') };
	LinkText::Renamed out = LinkText::Rename(L"{x} here", links, L'0', true, std::wstring::npos);
	CHECK(out.text == Code(L'3') + L"[Small " + Code(L'3') + L"Charm " + Code(L'3') + L"of " +
		Code(L'3') + L"Luck]" + Code(L'0') + L" here");
	REQUIRE(out.spans.size() == 1);
	CHECK(out.spans[0].start == 3);
	CHECK(out.spans[0].length == out.text.length() - 3 - 3 - 5);
}

TEST_CASE("a link whose name would pass the limit stays as it was") {
	std::vector<LinkText::Named> links = { Name(0, 3, L"Ring", L'3'), Name(8, 3, L"Shako", L'4') };
	LinkText::Renamed out = LinkText::Rename(L"{x} and {y}", links, L'0', false, 20);
	CHECK(out.text == Code(L'3') + L"[Ring]" + Code(L'0') + L" and {y}");
	CHECK(out.text.length() == 20);
	CHECK(out.links == std::vector<size_t>{ 0 });
}

TEST_CASE("a later link that fits is renamed after an earlier one that did not") {
	std::vector<LinkText::Named> links = { Name(0, 5, L"Longer name", L'3'), Name(6, 3, L"R", L'4') };
	LinkText::Renamed out = LinkText::Rename(L"{abc} {x}", links, L'0', false, 16);
	CHECK(out.text == L"{abc} " + Code(L'4') + L"[R]" + Code(L'0'));
	REQUIRE(out.spans.size() == 1);
	CHECK(out.spans[0].start == 9);
	CHECK(out.links == std::vector<size_t>{ 1 });
}

TEST_CASE("a link that overlaps the one before it, or runs past the text, is skipped") {
	std::vector<LinkText::Named> links = { Name(0, 5, L"A", L'3'), Name(2, 3, L"B", L'4'),
		Name(6, 9, L"C", L'1') };
	LinkText::Renamed out = LinkText::Rename(L"{abc} x", links, L'0', false, std::wstring::npos);
	CHECK(out.text == Code(L'3') + L"[A]" + Code(L'0') + L" x");
	CHECK(out.links == std::vector<size_t>{ 0 });
}
