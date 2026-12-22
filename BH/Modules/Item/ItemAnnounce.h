#pragma once
#include <string>
#include <vector>

/*
 * Which of the items the filter marks are named in chat. Kept as a place in the
 * list, and written to the settings file by name.
 */
namespace ItemAnnounce {

enum Which { Nothing, NewDrops, NewAndNearby };

inline std::vector<std::string> Names() {
	return { "Off", "New drops", "New and nearby" };
}

// Whether an item is named as it comes into view: one that has just dropped, or
// one that was already lying there.
inline bool Announces(unsigned int which, bool justDropped) {
	return which == NewAndNearby || (which == NewDrops && justDropped);
}

// A settings file last saved by BH 1.10 or earlier has switches in place of the
// list. Full names were themselves an announcement of every new drop, whether or
// not drops were switched on.
inline Which FromSwitches(bool drops, bool nearby, bool fullNames) {
	if (nearby)
		return NewAndNearby;
	return drops || fullNames ? NewDrops : Nothing;
}

}
