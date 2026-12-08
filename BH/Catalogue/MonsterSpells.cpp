#include "MonsterSpells.h"
#include "../TextTable.h"

namespace Bestiary {

namespace {

// The game counts life in 256ths and time in frames.
const int LifeParts = 256;
const int FramesPerSecond = 25;

// What the game does when a skill is used, by the number skills.txt gives it:
// the two that are not simply the firing of the skill's missile.
const int FamilyMissile = 85;	// fires the missile as far past its own as the monster is into its family
const int OwnDamage = 100;		// hits with the skill's own figures and fires nothing

const char* const ElementCodes[] = { "fire", "cold", "ltng", "pois", "mag" };
const Element ElementsCoded[] = { Fire, Cold, Lightning, Poison, Magic };

std::string Key(const std::string& text) {
	size_t start = text.find_first_not_of(" \t");
	if (start == std::string::npos)
		return std::string();
	size_t end = text.find_last_not_of(" \t");
	return TextTable::Lower(text.substr(start, end - start + 1));
}

int ElementOf(const std::string& code) {
	const std::string key = Key(code);
	for (size_t i = 0; i < sizeof(ElementCodes) / sizeof(ElementCodes[0]); i++)
		if (key == ElementCodes[i])
			return ElementsCoded[i];
	return NoElement;
}

// What the levels past the first add: so much a level over levels 2 to 8, 9
// to 16, 17 to 22, 23 to 28, and from 29 on.
long long Added(int level, const int steps[5]) {
	const int spans[] = { 1, 8, 16, 22, 28 };
	long long added = 0;
	for (int span = 0; span < 5; span++) {
		const int from = spans[span];
		const int to = span < 4 ? spans[span + 1] : level;
		if (level > from)
			added += (long long)steps[span] * ((level < to ? level : to) - from);
	}
	return added;
}

// The same for how long an element lasts, which has three spans: levels 2 to
// 8, 9 to 16, and from 17 on.
long long AddedLength(int level, const int steps[3]) {
	const int spans[] = { 1, 8, 16 };
	long long added = 0;
	for (int span = 0; span < 3; span++) {
		const int from = spans[span];
		const int to = span < 2 ? spans[span + 1] : level;
		if (level > from)
			added += (long long)steps[span] * ((level < to ? level : to) - from);
	}
	return added;
}

void ReadSteps(const TextTable& table, size_t row, const std::string& before, int count,
		int* steps) {
	for (int step = 0; step < count; step++)
		steps[step] = table.Int(row, before + std::to_string(step + 1));
}

}	// namespace

Blow Spells::At(const Figures& figures, int level) {
	Blow blow;
	blow.share = figures.share;
	const long long low = (figures.low + Added(level, figures.lowSteps)) << figures.shift;
	const long long high = (figures.high + Added(level, figures.highSteps)) << figures.shift;
	blow.physical = Range((int)(low / LifeParts), (int)(high / LifeParts));

	blow.element = figures.element;
	if (blow.element == NoElement)
		return blow;
	long long elementLow = (figures.elementLow + Added(level, figures.elementLowSteps))
		<< figures.shift;
	long long elementHigh = (figures.elementHigh + Added(level, figures.elementHighSteps))
		<< figures.shift;
	// Poison is given as what it takes each frame it lasts.
	if (blow.element == Poison) {
		const long long frames = figures.length + AddedLength(level, figures.lengthSteps);
		elementLow *= frames;
		elementHigh *= frames;
		blow.seconds = (int)((frames + FramesPerSecond / 2) / FramesPerSecond);
	}
	blow.elemental = Range((int)(elementLow / LifeParts), (int)(elementHigh / LifeParts));
	return blow;
}

Spells::Spells(const std::string& skillsText, const std::string& missilesText,
		const std::string& difficultyLevels) {
	TextTable skillTable(skillsText);
	for (size_t at = 0; at < skillTable.Rows(); at++) {
		const std::string name = Key(skillTable.Cell(at, "skill"));
		if (name.empty())
			continue;
		Skill skill;
		Figures& figures = skill.figures;
		figures.share = skillTable.Int(at, "srcdam");
		figures.shift = skillTable.Int(at, "hitshift");
		figures.low = skillTable.Int(at, "mindam");
		figures.high = skillTable.Int(at, "maxdam");
		ReadSteps(skillTable, at, "minlevdam", 5, figures.lowSteps);
		ReadSteps(skillTable, at, "maxlevdam", 5, figures.highSteps);
		figures.element = ElementOf(skillTable.Cell(at, "etype"));
		figures.elementLow = skillTable.Int(at, "emin");
		figures.elementHigh = skillTable.Int(at, "emax");
		ReadSteps(skillTable, at, "eminlev", 5, figures.elementLowSteps);
		ReadSteps(skillTable, at, "emaxlev", 5, figures.elementHighSteps);
		figures.length = skillTable.Int(at, "elen");
		ReadSteps(skillTable, at, "elevlen", 3, figures.lengthSteps);
		skill.act = skillTable.Int(at, "srvdofunc");
		skill.missiles[0] = Key(skillTable.Cell(at, "srvmissile"));
		skill.missiles[1] = Key(skillTable.Cell(at, "srvmissilea"));
		skills.emplace(name, skill);
	}

	TextTable missileTable(missilesText);
	for (size_t at = 0; at < missileTable.Rows(); at++) {
		const std::string name = Key(missileTable.Cell(at, "missile"));
		if (name.empty())
			continue;
		Missile missile;
		Figures& figures = missile.figures;
		figures.share = missileTable.Int(at, "srcdamage");
		figures.shift = missileTable.Int(at, "hitshift");
		figures.low = missileTable.Int(at, "mindamage");
		figures.high = missileTable.Int(at, "maxdamage");
		ReadSteps(missileTable, at, "minlevdam", 5, figures.lowSteps);
		ReadSteps(missileTable, at, "maxlevdam", 5, figures.highSteps);
		figures.element = ElementOf(missileTable.Cell(at, "etype"));
		figures.elementLow = missileTable.Int(at, "emin");
		figures.elementHigh = missileTable.Int(at, "emax");
		ReadSteps(missileTable, at, "minelev", 5, figures.elementLowSteps);
		ReadSteps(missileTable, at, "maxelev", 5, figures.elementHighSteps);
		figures.length = missileTable.Int(at, "elen");
		ReadSteps(missileTable, at, "elevlen", 3, figures.lengthSteps);
		missile.skill = Key(missileTable.Cell(at, "skill"));
		missile.ofFirer = missileTable.Flag(at, "missileskill");
		for (const char* column : { "submissile1", "hitsubmissile1", "explosionmissile" }) {
			const std::string next = Key(missileTable.Cell(at, column));
			if (!next.empty())
				missile.next.push_back(next);
		}
		missilePlaces.emplace(name, missileNames.size());
		missileNames.push_back(name);
		missiles.emplace(name, missile);
	}

	TextTable difficulties(difficultyLevels);
	for (size_t at = 0; at < difficulties.Rows(); at++)
		if (!difficulties.Cell(at, "name").empty())
			bonuses.push_back(difficulties.Int(at, "monsterskillbonus"));
}

int Spells::Bonus(int difficulty) const {
	return difficulty >= 0 && (size_t)difficulty < bonuses.size() ? bonuses[difficulty] : 0;
}

bool Spells::Fired(const std::string& name, int level, const Skill* firer, bool follow,
		Blow& blow) const {
	std::map<std::string, Missile>::const_iterator found = missiles.find(name);
	if (found == missiles.end())
		return false;
	const Missile& missile = found->second;
	std::map<std::string, Skill>::const_iterator named = skills.find(missile.skill);
	const Figures* figures = &missile.figures;
	if (missile.ofFirer && firer)
		figures = &firer->figures;
	else if (named != skills.end())
		figures = &named->second.figures;
	blow = At(*figures, level);
	if (blow.Harms())
		return true;
	// One that only carries another, as the line a wall of fire is laid along
	// does, is what the other does.
	for (size_t next = 0; follow && next < missile.next.size(); next++)
		if (Fired(missile.next[next], level, firer, false, blow))
			return true;
	return false;
}

bool Spells::OfMissile(const std::string& name, int level, Blow& blow) const {
	return Fired(Key(name), level, NULL, true, blow);
}

bool Spells::OfSkill(const std::string& name, int level, int place, Blow& blow) const {
	std::map<std::string, Skill>::const_iterator found = skills.find(Key(name));
	if (found == skills.end() || level <= 0)
		return false;
	const Skill& skill = found->second;
	for (std::string missile : skill.missiles) {
		if (missile.empty())
			continue;
		if (skill.act == FamilyMissile && place > 0) {
			std::map<std::string, size_t>::const_iterator at = missilePlaces.find(missile);
			if (at == missilePlaces.end() || at->second + place >= missileNames.size())
				continue;
			missile = missileNames[at->second + place];
		}
		if (Fired(missile, level, &skill, true, blow))
			return true;
	}
	if (skill.act == OwnDamage) {
		blow = At(skill.figures, level);
		blow.share = 0;
		return blow.Harms();
	}
	return false;
}

}
