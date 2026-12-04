#pragma once
#include <string>
#include <vector>
#include "SharedList.h"
#include "UnitMarks.h"

// How the townsfolk are marked on the automap: everyone the game gives a marker
// and a name there because they can be talked to.
//
// All of them start from one marker and one way of drawing a name. Each person can
// then have changes of their own laid over that, part by part.
//
// Pure, so it can be tested without the game.
namespace TownsfolkMarks {
	// Where a person is found, in the order they are listed in.
	enum Place {
		SeveralActs,
		ActOne,
		ActTwo,
		ActThree,
		ActFour,
		ActFive,
		PlaceCount
	};
	const char* PlaceLabel(Place place);

	// One person, however many rows of monstats.txt they have: the game has one for
	// each act somebody is in, and for each state they are found in.
	struct Person {
		const char* key;		// as the file writes them
		const char* name;		// as the game names them in English
		Place place;
		const char* where;		// where they are found, as a sentence
		std::vector<unsigned int> ids;
	};

	// Everyone who can be styled apart from the rest, by place and then by name.
	// Somebody the game marks who is not here is drawn as all townsfolk are.
	const std::vector<Person>& People();

	// The person a monstats.txt row is, as an index into People(), or -1.
	int PersonOf(unsigned int txtId);

	// A marker and the name over it. The name's colour is a TextColor.
	struct Mark {
		MapIconStyle style;
		bool named;
		unsigned int nameColor;

		// As the game draws them: its X in an off-white, and the name in gold.
		Mark();
	};

	enum NameChange {
		NameUnchanged,
		NameHidden,
		NameShown,
		NameChangeCount
	};

	// What one person has that differs from all townsfolk.
	struct Change : UnitMarks::Change {
		unsigned int name;			// a NameChange
		unsigned int nameColor;		// 0 for unchanged, or one past a TextColor

		Change() : name(NameUnchanged), nameColor(0) {};

		bool operator==(const Change& other) const;
		bool operator!=(const Change& other) const { return !(*this == other); };

		void Normalize();

		// The mark with what this changes changed.
		Mark Over(const Mark& everyone) const;
	};

	// The changes of everyone in People(), in its order, as the text of a JSON
	// object, and back. It holds only those who have any, and of each only what is
	// changed:
	//
	//   { "akara": { "icon": "star", "size": 4, "fill": "0x84", "border": "none",
	//                "borderWidth": 1, "name": "shown", "nameColor": "green" } }
	//
	// Reading answers false for text that is not an object, leaving nobody changed.
	// Anyone who is not in People() is passed over.
	std::string ToJson(const std::vector<Change>& changes);
	bool FromJson(const std::string& text, std::vector<Change>& changes);

	// The font the game writes a name on the automap in.
	const unsigned int NameFont = 6;

	// How many rows above the point a marker is drawn at its name's baseline is:
	// where the game has it, and as much higher as the marker stands taller than
	// the game's X.
	int NameRise(const MapIconStyle& style);

	typedef SharedList<Change> ChangeList;
}
