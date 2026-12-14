#include "RevealPlan.h"
#include <algorithm>

namespace RevealPlan {

namespace {

// Levels.txt: the first level of each act, and one past the last of act V.
const int ActStart[Acts + 1] = { 1, 40, 75, 103, 109, 137 };

bool IsLevel(int level) {
	return level >= 0 && level < LevelLimit;
}

void AddStop(std::vector<Stop>& stops, int act, unsigned int layer) {
	const Stop stop = { act, layer };
	if (std::find(stops.begin(), stops.end(), stop) == stops.end())
		stops.push_back(stop);
}

// "A", "A and B", "A, B and C".
std::string Listed(const std::vector<std::string>& names) {
	std::string text;
	for (size_t at = 0; at < names.size(); at++) {
		if (at > 0)
			text += at + 1 == names.size() ? " and " : ", ";
		text += names[at];
	}
	return text;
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

std::vector<Map> Maps(const std::vector<LevelFact>& levels) {
	std::vector<LevelFact> ordered;
	for (const LevelFact& fact : levels) {
		if (ActOf(fact.level) && !fact.name.empty())
			ordered.push_back(fact);
	}
	std::sort(ordered.begin(), ordered.end(),
		[](const LevelFact& a, const LevelFact& b) { return a.level < b.level; });

	// The levels of each layer, the layers in the order of their first levels.
	struct Layer {
		int act;
		unsigned int layer;
		int level;
		std::vector<std::string> names;
	};
	std::vector<Layer> layers;
	for (const LevelFact& fact : ordered) {
		const int act = ActOf(fact.level);
		Layer* found = NULL;
		for (Layer& layer : layers) {
			if (layer.act == act && layer.layer == fact.layer)
				found = &layer;
		}
		if (!found) {
			Layer layer = { act, fact.layer, fact.level };
			layers.push_back(layer);
			found = &layers.back();
		}
		if (std::find(found->names.begin(), found->names.end(), fact.name) == found->names.end())
			found->names.push_back(fact.name);
	}

	std::vector<Map> maps;
	for (const Layer& layer : layers) {
		const bool town = layer.level == FirstLevel(layer.act);
		const std::string name = "Act " + std::to_string(layer.act) + ": " +
			(town ? layer.names.front() + " and wilderness" : Listed(layer.names));
		Map* found = NULL;
		for (Map& map : maps) {
			if (map.act == layer.act && map.name == name)
				found = &map;
		}
		if (!found) {
			Map map = { layer.level, layer.act, name };
			maps.push_back(map);
			found = &maps.back();
		}
		found->layers.push_back(layer.layer);
	}
	return maps;
}

std::vector<Stop> Ahead(const std::vector<unsigned int>& chosen, const std::vector<Map>& maps,
		bool towns, int acts, int playerLevel, LayerOf layerOf) {
	std::vector<Stop> picked;
	if (towns) {
		for (int act = 1; act <= acts && act <= Acts; act++)
			AddStop(picked, act, layerOf(FirstLevel(act)));
	}
	for (const Map& map : maps) {
		if (map.act > acts)
			continue;
		if (std::find(chosen.begin(), chosen.end(), (unsigned int)map.level) == chosen.end())
			continue;
		for (unsigned int layer : map.layers)
			AddStop(picked, map.act, layer);
	}

	const int playerAct = ActOf(playerLevel);
	const unsigned int playerLayer = playerAct ? layerOf(playerLevel) : 0;
	std::vector<Stop> stops;
	for (int act = 1; act <= Acts; act++) {
		for (const Stop& stop : picked) {
			if (stop.act == act && !(act == playerAct && stop.layer == playerLayer))
				stops.push_back(stop);
		}
	}
	for (const Stop& stop : picked) {
		if (stop.act == playerAct && stop.layer == playerLayer)
			stops.push_back(stop);
	}
	return stops;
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
