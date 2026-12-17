#include "LabelTokens.h"
#include <cctype>
#include "ItemFilter.h"

namespace LabelTokens {
	namespace {
		// A stat's token is this and a number, so it is listed without the
		// number and finished with the caret where the number goes.
		const char* const StatKey = "STAT-";

		bool InWord(char c) {
			return std::isalnum((unsigned char)c) || c == '_' || c == '-';
		}

		std::string Upper(const std::string& text) {
			std::string upper(text);
			for (char& c : upper)
				c = (char)std::toupper((unsigned char)c);
			return upper;
		}

		bool AllDigits(const std::string& text) {
			for (char c : text)
				if (!std::isdigit((unsigned char)c))
					return false;
			return true;
		}

		// 0 where label starts with typed, 1 where a word of it does, 2 where
		// typed is anywhere in it, in stat or in also, and -1 where it is in none
		// of them.
		int StatRank(const std::string& label, const std::string& stat,
				const std::string& also, const std::string& typed) {
			size_t at = label.find(typed);
			if (at == 0)
				return 0;
			for (; at != std::string::npos; at = label.find(typed, at + 1))
				if (label[at - 1] == ' ')
					return 1;
			if (label.find(typed) != std::string::npos || stat.find(typed) != std::string::npos ||
					also.find(typed) != std::string::npos)
				return 2;
			return -1;
		}

		// 0 where key starts with word, 1 where a part of it after an
		// underscore or a hyphen does, 2 where word is in it anywhere else, and
		// -1 where it is not in it.
		int Rank(const std::string& key, const std::string& word) {
			size_t at = key.find(word);
			if (at == std::string::npos)
				return -1;
			if (at == 0)
				return 0;
			for (; at != std::string::npos; at = key.find(word, at + 1))
				if (key[at - 1] == '_' || key[at - 1] == '-')
					return 1;
			return 2;
		}
	}

	std::string Token::Written() const {
		return "%" + std::string(key) + "%";
	}

	std::string Token::Shown() const {
		return kind == Stat ? "%" + std::string(key) + "n%" : Written();
	}

	size_t Token::Caret() const {
		return kind == Stat ? Written().length() - 1 : Written().length();
	}

	const std::vector<Token>& All() {
		static const std::vector<Token> tokens = {
			{ "NAME", Item, "The item's name, after any name parts have changed it." },
			{ "BASENAME", Item, "The name of the item's base, such as Archon Plate, whatever its quality." },
			{ "CODE", Item, "The three letter code of the item's base, such as uap." },
			{ "ILVL", Item, "The item's level." },
			{ "ALVL", Item, "The item's affix level: the level its magic properties were rolled at, "
				"worked out from its item level and its base." },
			{ "CRAFTALVL", Item, "The affix level the item would roll at if crafted now: from half "
				"its item level and half the character's level." },
			{ "LVLREQ", Item, "The level a character needs to use the item, the lowest of any class." },
			{ "SOCKETS", Item, "How many sockets the item has." },
			{ "USEDSOCKETS", Item, "How many of the item's sockets are filled." },
			{ "PRICE", Item, "What a vendor pays for the item, in gold. Empty for a quest item." },
			{ "WPNSPD", Item, "The speed of the item's base, from the game's tables. Lower is faster." },
			{ "RANGE", Item, "How far the item's base reaches past the character, for a weapon." },
			{ "GEMTYPE", Gem, "A gem's kind, such as Amethyst. Empty for an item that is not a gem." },
			{ "GEMLEVEL", Gem, "A gem's grade, such as Flawless. Empty for an item that is not a gem." },
			{ "RUNENUM", Rune, "A rune's number, from 1 for El to 33 for Zod. 0 for an item that is "
				"not a rune." },
			{ "RUNENAME", Rune, "A rune's name, such as Ber. Empty for an item that is not a rune." },
			{ StatKey, Stat, "The value of a stat on the item, with the stat's number from "
				"ItemStatCost.txt in place of n: %STAT-194% is its sockets. Life and mana are in "
				"whole points." },
			{ "NL", Layout, "Starts a new line." },
			{ "WHITE", Colour, "What follows is white." },
			{ "RED", Colour, "What follows is red." },
			{ "GREEN", Colour, "What follows is green, as a set item is named." },
			{ "BLUE", Colour, "What follows is blue, as a magic item is named." },
			{ "GOLD", Colour, "What follows is gold, as a unique is named." },
			{ "GRAY", Colour, "What follows is gray, as an ethereal or socketed item is named." },
			{ "BLACK", Colour, "What follows is black." },
			{ "TAN", Colour, "What follows is tan." },
			{ "ORANGE", Colour, "What follows is orange, as a crafted item is named." },
			{ "YELLOW", Colour, "What follows is yellow, as a rare is named." },
			{ "PURPLE", Colour, "What follows is purple." },
			{ "DARK_GREEN", Colour, "What follows is dark green." },
			{ "CORAL", Colour, "What follows is coral. Only under Glide: red under any other "
				"renderer." },
			{ "SAGE", Colour, "What follows is sage. Only under Glide: green under any other "
				"renderer." },
			{ "TEAL", Colour, "What follows is teal. Only under Glide: blue under any other "
				"renderer." },
			{ "LIGHT_GRAY", Colour, "What follows is light gray. Only under Glide: gray under any "
				"other renderer." },
		};
		return tokens;
	}

	const char* KindName(Kind kind) {
		switch (kind) {
			case Item: return "Item";
			case Gem: return "Gem";
			case Rune: return "Rune";
			case Stat: return "Stat";
			case Layout: return "Layout";
			case Colour: return "Colour";
		}
		return "";
	}

	int MapColor(const Token& token) {
		if (token.kind != Colour)
			return -1;
		ColorReplace colors[] = { MAP_COLOR_REPLACEMENTS };
		for (const ColorReplace& color : colors)
			if (color.key == token.key)
				return color.value;
		return -1;
	}

	bool TypedAt(const std::string& text, size_t caret, Typed& typed) {
		if (caret > text.length())
			return false;
		size_t start = caret;
		while (start > 0 && InWord(text[start - 1]))
			start--;
		if (start == 0 || text[start - 1] != '%')
			return false;
		size_t sign = start - 1;
		size_t before = 0;
		for (size_t i = 0; i < sign; i++)
			if (text[i] == '%')
				before++;
		if (before % 2 != 0)
			return false;

		size_t end = caret;
		while (end < text.length() && InWord(text[end]))
			end++;
		if (end < text.length() && text[end] == '%')
			end++;
		typed.from = sign;
		typed.length = end - sign;
		typed.word = text.substr(start, caret - start);
		return true;
	}

	bool TypingStat(const std::string& word, std::string& typed) {
		const std::string key = StatKey;
		if (Upper(word.substr(0, key.length())) != key)
			return false;
		typed = word.substr(key.length());
		return true;
	}

	std::vector<const StatEntry*> MatchingStats(const std::string& typed,
			const std::vector<StatEntry>& stats) {
		std::vector<const StatEntry*> found;
		if (AllDigits(typed)) {
			for (const StatEntry& each : stats)
				if (std::to_string(each.number).compare(0, typed.length(), typed) == 0)
					found.push_back(&each);
			return found;
		}
		const std::string wanted = Upper(typed);
		std::vector<const StatEntry*> ranked[3];
		for (const StatEntry& each : stats) {
			int rank = StatRank(Upper(each.label), Upper(each.stat), Upper(each.also), wanted);
			if (rank >= 0)
				ranked[rank].push_back(&each);
		}
		for (const std::vector<const StatEntry*>& each : ranked)
			found.insert(found.end(), each.begin(), each.end());
		return found;
	}

	std::string WrittenStat(int number) {
		return "%" + std::string(StatKey) + std::to_string(number) + "%";
	}

	std::vector<const Token*> Matching(const std::string& word, Where where) {
		const std::string wanted = Upper(word);
		std::vector<const Token*> ranked[3];
		for (const Token& token : All()) {
			if (where == InDescription && std::string(token.key) == "NAME")
				continue;
			int rank = Rank(token.key, wanted);
			if (rank >= 0)
				ranked[rank].push_back(&token);
		}
		std::vector<const Token*> found;
		for (const std::vector<const Token*>& each : ranked)
			found.insert(found.end(), each.begin(), each.end());
		return found;
	}
}
