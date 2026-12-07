#include "BestiaryText.h"
#include <cstdlib>
#include "../Tracking/PlayFormat.h"

using namespace Bestiary;

namespace BestiaryText {

std::string Figures(const Range& range) {
	std::string text = PlayFormat::Count(range.low);
	if (range.high != range.low)
		text += "-" + PlayFormat::Count(range.high);
	return text;
}

std::string BriefFigures(const Range& range) {
	if (range.high == range.low || range.high < 100000)
		return Figures(range);
	return PlayFormat::Count((range.low + 500) / 1000) + "k-" +
		PlayFormat::Count((range.high + 500) / 1000) + "k";
}

bool LevelSpan::Holds(int level) const {
	if (!IsSet())
		return true;
	return level > 0 && (low <= 0 || level >= low) && (high <= 0 || level <= high);
}

namespace {
	int ReadEnd(const std::string& text) {
		size_t first = text.find_first_not_of(" \t");
		size_t last = text.find_last_not_of(" \t");
		if (first == std::string::npos)
			return 0;
		const std::string digits = text.substr(first, last - first + 1);
		if (digits.length() > 4 || digits.find_first_not_of("0123456789") != std::string::npos)
			return 0;
		return std::atoi(digits.c_str());
	}
}

LevelSpan ReadSpan(const std::string& low, const std::string& high) {
	return LevelSpan(ReadEnd(low), ReadEnd(high));
}

std::string Describe(const LevelSpan& span) {
	if (!span.IsSet())
		return "";
	if (span.low <= 0)
		return "level " + std::to_string(span.high) + " and below";
	if (span.high <= 0)
		return "level " + std::to_string(span.low) + " and above";
	if (span.low == span.high)
		return "level " + std::to_string(span.low);
	return "level " + std::to_string(span.low) + " to " + std::to_string(span.high);
}

std::string KindLine(const Monster& monster) {
	std::string line = KindNames[monster.kind];
	if (monster.undead)
		line += " - Undead";
	if (monster.demon)
		line += " - Demon";
	return line;
}

std::vector<std::string> Damage(const Form& form, int players) {
	std::vector<std::string> figures;
	for (int attack = 0; attack < AttackCount; attack++) {
		const Range damage = DamageWith(form.damage[attack], players);
		if (damage.high <= 0)
			continue;
		const std::string figure = Figures(damage);
		if (figures.empty() || figures.back() != figure)
			figures.push_back(figure);
	}
	return figures;
}

std::vector<std::string> PlayerCounts() {
	std::vector<std::string> counts;
	for (int players = 1; players <= MostPlayers; players++)
		counts.push_back(std::to_string(players));
	return counts;
}

// The game gives a super unique one more in Nightmare and two more in Hell.
std::string RandomModifiers(const Monster& monster, Difficulty difficulty) {
	if (monster.superUnique < 0)
		return "";
	const bool alone = monster.modifiers.empty();
	switch (difficulty) {
		case Nightmare:	return alone ? "One modifier at random" : "and one more at random";
		case Hell:		return alone ? "Two modifiers at random" : "and two more at random";
		default:		return "";
	}
}

bool Listed(const Monster& monster, Difficulty difficulty) {
	if (!monster.forms[difficulty].found.empty())
		return true;
	for (int each = 0; each < DifficultyCount; each++) {
		if (!monster.forms[each].found.empty())
			return false;
	}
	return true;
}

}
