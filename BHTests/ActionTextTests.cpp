#include "doctest.h"
#include <regex>
#include <string>
#include <vector>
#include "ItemFilter.h"

/*
 * How the tokens of a rule's text are read. The filter language was first
 * written down as regular expressions, which are kept here as what the scans
 * are held to.
 */

namespace {

bool IsHex(char c) {
	return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

bool IsDigit(char c) {
	return c >= '0' && c <= '9';
}

std::string UpcasedByPattern(std::string text) {
	static const std::regex pattern(
		R"(^(?:(?:%[^%]*%)|[^%])*%((?:\w|_|-)*?[a-z]+?(?:\w|_|-)*?)%)",
		std::regex_constants::ECMAScript);
	std::smatch match;
	while (std::regex_search(text, match, pattern)) {
		for (size_t i = match.position(1); i < (size_t)(match.position(1) + match.length(1)); i++)
			text[i] = (char)toupper((unsigned char)text[i]);
	}
	return text;
}

std::string Upcased(std::string text) {
	UpcaseTokens(text);
	return text;
}

struct Taken {
	bool found;
	std::string value;
	std::string rest;

	bool operator==(const Taken& other) const {
		return found == other.found && value == other.value && rest == other.rest;
	}
};

Taken TakenByPattern(std::string text, const std::string& key, const char* value) {
	const std::regex pattern("%" + key + "-(" + value + ")%",
		std::regex_constants::ECMAScript | std::regex_constants::icase);
	Taken taken = { false, "", text };
	std::smatch match;
	if (std::regex_search(text, match, pattern)) {
		taken.found = true;
		taken.value = match[1].str();
		taken.rest = text;
		taken.rest.erase(match.position(0), match.length(0));
	}
	return taken;
}

Taken TakenByScan(std::string text, const std::string& key, bool (*allowed)(char), size_t most) {
	Taken taken = { false, "", "" };
	taken.found = TakeKeyedValue(text, key, allowed, most, taken.value);
	taken.rest = text;
	return taken;
}

const std::vector<std::string>& Texts() {
	static const std::vector<std::string> texts = {
		"",
		"%",
		"%%",
		"%%%",
		"plain",
		"%name%",
		"%NAME%",
		"%white%%name%",
		"%dark_green%%Name%{%red%Sockets: %sock%}",
		"%name% 100% better %red%",
		"100% %name%",
		"%two words%%red%",
		"%two words% %red%",
		"%red",
		"red%",
		"%stat-39%",
		"%map-1f%%border-0A%%name%",
		"%MAP-1F%",
		"%Map-1f% and %MAP-20%",
		"%MAP-% %MAP-12345% %MAP-g1% %MAP-9B%",
		"%MAP-12345%",
		"%MAP-1",
		"%MAP-1F",
		"%MAP",
		"%MAP-",
		"x%MAP-1F",
		"%DOT-ff%%PX-0%%LINE-abcd%%NOTIFY-dead%",
		"%NOTIFY-DEAD%%MAP%",
		"%TIER-3%",
		"%tier-9%%name%",
		"%TIER-12%",
		"%TIER-a%",
		"%TIER-%",
		"% %TIER-4%",
		"%%TIER-4%",
		"%a%TIER-4%",
		"%MAPMAP-1F%",
		"%BORDER-1%%BORDER-2%",
		"%border-1F",
		"\xFF" "c1%name%\xFF" "c0 %\xFFred%",
		"%name%%continue%%notrack%",
		"%-%%_%%a-b_c%%A-B_C1%",
		"%a.b%%c%",
	};
	return texts;
}

}  // namespace

TEST_CASE("Tokens are put in capitals wherever the pattern they were first written as would") {
	for (const std::string& text : Texts())
		CHECK_MESSAGE(Upcased(text) == UpcasedByPattern(text), text);

	CHECK(Upcased("%dark_green%%Name%{%red%Sockets: %sock%}") == "%DARK_GREEN%%NAME%{%RED%Sockets: %SOCK%}");
	CHECK(Upcased("%two words%%red%") == "%two words%%RED%");
	// Signs pair up from the start, so a stray one takes the token after it.
	CHECK(Upcased("100% %name%") == "100% %name%");
	CHECK(Upcased("%name% 100% better %red%") == "%NAME% 100% better %red%");
}

TEST_CASE("A keyed value is taken wherever the pattern it was first written as would") {
	const char* colours[] = { "BORDER", "MAP", "DOT", "PX", "LINE", "NOTIFY" };
	for (const std::string& text : Texts()) {
		for (const char* key : colours)
			CHECK_MESSAGE(TakenByScan(text, key, IsHex, 4) == TakenByPattern(text, key, "[a-f0-9]{1,4}"),
				text << " for " << key);
		CHECK_MESSAGE(TakenByScan(text, "TIER", IsDigit, 1) == TakenByPattern(text, "TIER", "[0-9]"), text);
	}

	Taken taken = TakenByScan("%MAP-% %MAP-12345% %MAP-g1% %Map-9b%!", "MAP", IsHex, 4);
	CHECK(taken.found);
	CHECK(taken.value == "9b");
	CHECK(taken.rest == "%MAP-% %MAP-12345% %MAP-g1% !");
}

TEST_CASE("A rule's action reads its colours and its tier out of its text") {
	std::string text = "%red%%name%%map-1f%%Border-0A%%DOT-ff%%px-0%%line-abcd%%notify-4%%tier-3%{%blue%two}%continue%";
	Action action;
	BuildAction(&text, &action);
	CHECK(action.name == "%RED%%NAME%");
	CHECK(action.description == "%BLUE%two");
	CHECK(action.colorOnMap == 0x1F);
	CHECK(action.borderColor == 0x0A);
	CHECK(action.dotColor == 0xFF);
	CHECK(action.pxColor == 0);
	CHECK(action.lineColor == 0xABCD);
	CHECK(action.notifyColor == 4);
	CHECK(action.pingLevel == 3);
	CHECK_FALSE(action.stopProcessing);

	text = "%name%";
	Action plain;
	BuildAction(&text, &plain);
	CHECK(plain.name == "%NAME%");
	CHECK(plain.colorOnMap == UNDEFINED_COLOR);
	CHECK(plain.borderColor == UNDEFINED_COLOR);
	CHECK(plain.pingLevel == 0);
	CHECK(plain.stopProcessing);
}
