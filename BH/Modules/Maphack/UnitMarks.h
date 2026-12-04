#pragma once
#include <vector>
#include "../Forge/ForgeCodec.h"
#include "../../Drawing/MapIcon/MapIconStyle.h"

// What marking a monster and marking one of the townsfolk have in common: the X
// both start as, and a change to part of a marker, laid over the marker that
// whatever it marks starts from.
//
// Pure but for Draw(), so it can be tested without the game.
namespace UnitMarks {
	// The X, as the game draws one: an outline, in one colour.
	MapIconStyle CrossStyle(unsigned int color);

	// Whether the style is a shape drawn as nothing but its one pixel outline.
	bool IsOutlineOnly(const MapIconStyle& style);

	// The icons such a marker can be given, in the order they are offered: every
	// one but the game's chest sprite, which is a chest wherever it is drawn.
	std::vector<MapIcon::Icon> Icons();

	enum LineChange {
		LineUnchanged,
		LineOff,
		LineOn,
		LineChangeCount
	};

	// The style's icon, size, fill and border are the icon; its line colour is the
	// line's. The style's own line flag is not used.
	struct Change {
		bool setsIcon;
		unsigned int line;		// a LineChange
		MapIconStyle style;

		Change();

		bool operator==(const Change& other) const;
		bool operator!=(const Change& other) const { return !(*this == other); };

		// Puts whatever of the style is not changed back as a new change has it,
		// so that two which do the same thing are equal.
		void Normalize();

		// The style with what this changes changed.
		void Apply(MapIconStyle& onto) const;

		// Its fields in an object of the Forge's file, which holds only what is
		// changed, and back. A field that cannot be read is as though it were not
		// there.
		void Encode(ForgeCodec::Json& entry) const;
		void Decode(const ForgeCodec::Json& entry);
	};

	// The field of an object, or NULL where it has none by that name.
	const ForgeCodec::Json* Member(const ForgeCodec::Json& object, const char* key);

	// Draws a marker centred on a point of the automap, its line coming from where
	// the player is. Defined in UnitMarksDraw.cpp.
	void Draw(const MapIconStyle& style, int x, int y, int playerX, int playerY);
}
