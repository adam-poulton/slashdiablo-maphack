#pragma once
#include <string>
#include <vector>
#include "ItemForge.h"

// The item filter the Forge edits, as the text of the file it is kept in.
//
// The four lists are kept apart, each as a JSON array, since each is a value
// the file holds under a name of its own:
//
//   "tiers": [ { "name": "T1", "label": "%ORANGE%T1 %NAME%", "icon": "square",
//       "size": 4, "fill": "0x60", "border": "none", "borderWidth": 1,
//       "line": "drawn", "lineColor": "0x68", "notify": 8, "sound": 0,
//       "pingLevel": 0, "noTracking": false } ]
//
//   "nameParts": [ { "name": "Ethereal", "condition": "ETH", "change": "prefix",
//       "text": "%DARK_GREEN%Eth " } ]
//
//   "groups": [ { "name": "Runes", "condition": "!CLASSIC", "rules": [
//       { "condition": "RUNE>28", "tier": "T1", "pingLevel": 2,
//         "description": "%WHITE%Keep" },
//       { "condition": "RUNE<10", "hide": true } ] } ]
//
//   "testItems": [ { "name": "My amulet", "item": "amu UNI !ID ILVL=60" } ]
//
// A tier is written with every part of its look. A rule is written with the
// parts it sets itself, and a part that is not there is taken from its tier, so
// the icon's fields go together under "icon" and the line's under "line". A
// notification is a text colour's number, "default" or "off". A sound is the
// game's number for it, or the key of a file in the sounds folder, as in
// "sounds/AlertSound1.mp3". A rule or a group that is off has "enabled": false, and
// one that is locked "locked": true.
//
// Reading answers false for text that is not an array, leaving the list empty.
// An entry that is not an object is passed over, and a field that cannot be read
// is as though it were not there. What is read is not yet in the form
// Normalize() gives: a rule can name a tier the tiers do not hold until the two
// lists are put together.
namespace ItemForge {
	std::string TiersToJson(const std::vector<Tier>& tiers);
	bool TiersFromJson(const std::string& text, std::vector<Tier>& tiers);

	std::string NamePartsToJson(const std::vector<NamePart>& parts);
	bool NamePartsFromJson(const std::string& text, std::vector<NamePart>& parts);

	std::string GroupsToJson(const std::vector<Group>& groups);
	bool GroupsFromJson(const std::string& text, std::vector<Group>& groups);

	std::string TestItemsToJson(const std::vector<TestItem>& items);
	bool TestItemsFromJson(const std::string& text, std::vector<TestItem>& items);
}
