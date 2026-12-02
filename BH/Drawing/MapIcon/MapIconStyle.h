#pragma once
#include <string>
#include <vector>
#include "MapIcon.h"

// How one kind of marker is drawn on the automap: the icon at the marker, and a
// line to it from the player.
//
// A colour of MapIcon::NoColor leaves that part of the icon out. The line keeps
// its colour while it is off, so turning it back on does not lose the colour that
// was chosen for it.
//
// Each colour has an opacity, in percent. The icon's are chosen in the quarters a
// box can be drawn at, and the line's finely, since it is drawn as a line.
struct MapIconStyle {
	static const Drawing::Opacity::Steps IconOpacitySteps = Drawing::Opacity::Quarters;
	static const Drawing::Opacity::Steps LineOpacitySteps = Drawing::Opacity::Smooth;

	unsigned int icon;		// a MapIcon::Icon, held as the number the config reads into
	unsigned int size;
	unsigned int fillColor;
	unsigned int fillOpacity;
	unsigned int borderColor;
	unsigned int borderOpacity;
	unsigned int borderWidth;
	bool line;
	unsigned int lineColor;
	unsigned int lineOpacity;

	MapIconStyle() : icon(MapIcon::Square), size(1), fillColor(0xFF),
		fillOpacity(Drawing::Opacity::Full), borderColor(MapIcon::NoColor),
		borderOpacity(Drawing::Opacity::Full), borderWidth(MapIcon::MinBorder), line(false),
		lineColor(0xFF), lineOpacity(Drawing::Opacity::Full) {};

	MapIcon::Icon Icon() const {
		return icon < MapIcon::IconCount ? (MapIcon::Icon)icon : MapIcon::None;
	};

	MapIcon::Look Look() const {
		return MapIcon::Look(fillColor, borderColor, borderWidth, fillOpacity, borderOpacity);
	};

	// Whether the icon puts anything at the marker: the game's sprite always does,
	// and a shape does in whichever of its colours it has.
	bool DrawsIcon() const {
		MapIcon::Icon shown = Icon();
		return shown == MapIcon::Chest || (MapIcon::IsShape(shown) && Look().Draws());
	};

	// Whether the style puts anything on the map at all.
	bool Draws() const { return DrawsIcon() || line; };

	bool operator==(const MapIconStyle& other) const {
		return icon == other.icon && size == other.size &&
			fillColor == other.fillColor && fillOpacity == other.fillOpacity &&
			borderColor == other.borderColor && borderOpacity == other.borderOpacity &&
			borderWidth == other.borderWidth && line == other.line &&
			lineColor == other.lineColor && lineOpacity == other.lineOpacity;
	};
	bool operator!=(const MapIconStyle& other) const { return !(*this == other); };
};

// A style that changes only part of another, where it is edited: whether it has
// an icon of its own, and what it does to the line. A part it leaves alone is
// shown as the base has it, the base being whatever the style is laid over.
struct MapIconOverride {
	// What line holds, in the order they are offered.
	enum Line { LineUnchanged, LineOff, LineOn };

	bool* setsIcon;
	unsigned int* line;
	const MapIconStyle* base;

	MapIconOverride() : setsIcon(NULL), line(NULL), base(NULL) {};
	MapIconOverride(bool* setsIcon, unsigned int* line, const MapIconStyle* base) :
		setsIcon(setsIcon), line(line), base(base) {};

	// The base with the style's own parts laid over it.
	MapIconStyle Over(const MapIconStyle& style) const {
		MapIconStyle shown = base ? *base : style;
		if (!setsIcon || *setsIcon) {
			shown.icon = style.icon;
			shown.size = style.size;
			shown.fillColor = style.fillColor;
			shown.fillOpacity = style.fillOpacity;
			shown.borderColor = style.borderColor;
			shown.borderOpacity = style.borderOpacity;
			shown.borderWidth = style.borderWidth;
		}
		if (line && *line == LineOff) {
			shown.line = false;
		} else if (line && *line == LineOn) {
			shown.line = true;
			shown.lineColor = style.lineColor;
			shown.lineOpacity = style.lineOpacity;
		}
		return shown;
	};
};

// What can be changed about a style where it is edited. The colours always can,
// as they are what every marker has; the rest is the caller's to offer.
struct MapIconOptions {
	std::vector<MapIcon::Icon> icons;	// the icons offered, in order; none for a fixed icon
	bool size;
	bool line;
	bool preview;		// whether the editor shows the style over its controls

	MapIconOptions() : size(false), line(false), preview(true) {};
	MapIconOptions(std::vector<MapIcon::Icon> icons, bool size, bool line) :
		icons(icons), size(size), line(line), preview(true) {};
};
