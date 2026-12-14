#include "RevealPlan.h"

namespace RevealPlan {

namespace {

// Levels.txt: the first level of each act, and one past the last of act V.
const int ActStart[Acts + 1] = { 1, 40, 75, 103, 109, 137 };

bool IsLevel(int level) {
	return level >= 0 && level < LevelLimit;
}

}

int FirstLevel(int act) {
	return act >= 1 && act <= Acts ? ActStart[act - 1] : 0;
}

int EndLevel(int act) {
	return act >= 1 && act <= Acts ? ActStart[act] : 0;
}

int ActOf(int level) {
	for (int act = 1; act <= Acts; act++) {
		if (level >= FirstLevel(act) && level < EndLevel(act))
			return act;
	}
	return 0;
}

void Ledger::Reset() {
	for (int level = 0; level < LevelLimit; level++)
		revealed[level] = false;
	layers.clear();
}

bool Ledger::LevelRevealed(int level) const {
	return IsLevel(level) && revealed[level];
}

bool Ledger::LayerRevealed(unsigned int layer) const {
	return layers.count(layer) != 0;
}

void Ledger::MarkLevelRevealed(int level) {
	if (IsLevel(level))
		revealed[level] = true;
}

void Ledger::MarkLayerRevealed(unsigned int layer) {
	layers.insert(layer);
}

std::vector<int> Ledger::Plan(int act, unsigned int layer, LayerOf layerOf) const {
	std::vector<int> levels;
	for (int level = FirstLevel(act); level < EndLevel(act); level++) {
		if (!revealed[level] && layerOf(level) == layer)
			levels.push_back(level);
	}
	return levels;
}

}
