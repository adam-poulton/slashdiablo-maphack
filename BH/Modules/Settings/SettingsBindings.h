#pragma once
#include <map>
#include <vector>

/*
 * What the settings window works out about the keys its settings are bound
 * to. Kept apart from the registry and from every hook, so it can be worked
 * through without a game.
 */
namespace Settings {
namespace Bindings {

// For each binding, the others on the same key, by their places in the list
// and in its order. A binding nobody has set, whose key is 0, shares with
// nothing.
inline std::vector<std::vector<size_t>> Sharing(const std::vector<unsigned int>& keys) {
	std::map<unsigned int, std::vector<size_t>> byKey;
	for (size_t i = 0; i < keys.size(); i++) {
		if (keys[i])
			byKey[keys[i]].push_back(i);
	}
	std::vector<std::vector<size_t>> sharing(keys.size());
	for (size_t i = 0; i < keys.size(); i++) {
		if (!keys[i])
			continue;
		for (size_t other : byKey[keys[i]]) {
			if (other != i)
				sharing[i].push_back(other);
		}
	}
	return sharing;
}

}
}
