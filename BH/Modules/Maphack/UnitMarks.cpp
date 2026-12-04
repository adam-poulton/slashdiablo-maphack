#include "UnitMarks.h"

using ForgeCodec::Json;

namespace UnitMarks {
	namespace {
		const char* const LineKeys[LineChangeCount] = { "", "none", "drawn" };

		// The size the game draws its X at.
		const unsigned int CrossSize = 4;
	}

	MapIconStyle CrossStyle(unsigned int color) {
		MapIconStyle style;
		style.icon = MapIcon::Cross;
		style.size = CrossSize;
		style.fillColor = MapIcon::NoColor;
		style.borderColor = color;
		style.borderWidth = MapIcon::MinBorder;
		style.line = false;
		style.lineColor = color;
		return style;
	}

	bool IsOutlineOnly(const MapIconStyle& style) {
		return MapIcon::IsShape(style.Icon()) && style.Icon() != MapIcon::Circle &&
			style.fillColor == MapIcon::NoColor && style.borderColor != MapIcon::NoColor &&
			style.borderWidth == MapIcon::MinBorder;
	}

	std::vector<MapIcon::Icon> Icons() {
		std::vector<MapIcon::Icon> icons;
		for (int icon = 0; icon < MapIcon::IconCount; icon++)
			if (icon != MapIcon::Chest)
				icons.push_back((MapIcon::Icon)icon);
		return icons;
	}

	Change::Change() : setsIcon(false), line(LineUnchanged), style(CrossStyle(0xFF)) {
	}

	bool Change::operator==(const Change& other) const {
		return setsIcon == other.setsIcon && line == other.line && style == other.style;
	}

	void Change::Normalize() {
		if (line >= LineChangeCount)
			line = LineUnchanged;
		const MapIconStyle fresh = Change().style;
		if (!setsIcon) {
			style.icon = fresh.icon;
			style.size = fresh.size;
			style.fillColor = fresh.fillColor;
			style.fillOpacity = fresh.fillOpacity;
			style.borderColor = fresh.borderColor;
			style.borderOpacity = fresh.borderOpacity;
			style.borderWidth = fresh.borderWidth;
		}
		if (line != LineOn) {
			style.lineColor = fresh.lineColor;
			style.lineOpacity = fresh.lineOpacity;
		}
		style.line = false;
	}

	void Change::Apply(MapIconStyle& onto) const {
		if (setsIcon) {
			onto.icon = style.icon;
			onto.size = style.size;
			onto.fillColor = style.fillColor;
			onto.fillOpacity = style.fillOpacity;
			onto.borderColor = style.borderColor;
			onto.borderOpacity = style.borderOpacity;
			onto.borderWidth = style.borderWidth;
		}
		if (line == LineOff) {
			onto.line = false;
		} else if (line == LineOn) {
			onto.line = true;
			onto.lineColor = style.lineColor;
			onto.lineOpacity = style.lineOpacity;
		}
	}

	const Json* Member(const Json& object, const char* key) {
		Json::const_iterator found = object.find(key);
		return found == object.end() ? NULL : &*found;
	}

	// An opacity is written only where it is not full, which is what one that is
	// not there is read as.
	void Change::Encode(Json& entry) const {
		if (setsIcon) {
			entry["icon"] = ForgeCodec::EncodeIcon(style.icon);
			entry["size"] = style.size;
			entry["fill"] = ForgeCodec::EncodeColor(style.fillColor);
			if (style.fillOpacity != Drawing::Opacity::Full)
				entry["fillOpacity"] = style.fillOpacity;
			entry["border"] = ForgeCodec::EncodeColor(style.borderColor);
			if (style.borderOpacity != Drawing::Opacity::Full)
				entry["borderOpacity"] = style.borderOpacity;
			entry["borderWidth"] = style.borderWidth;
		}
		if (line == LineOff || line == LineOn)
			entry["line"] = LineKeys[line];
		if (line == LineOn) {
			entry["lineColor"] = ForgeCodec::EncodeColor(style.lineColor);
			if (style.lineOpacity != Drawing::Opacity::Full)
				entry["lineOpacity"] = style.lineOpacity;
		}
	}

	// The icon is what says one is set. The rest of it is read where it is given
	// and left at the X's where it is not.
	void Change::Decode(const Json& entry) {
		const Json* icon = Member(entry, "icon");
		if (icon && ForgeCodec::DecodeIcon(*icon, style.icon)) {
			setsIcon = true;
			if (const Json* size = Member(entry, "size"))
				ForgeCodec::DecodeCount(*size, MapIcon::MinSize, MapIcon::MaxSize, style.size);
			if (const Json* fill = Member(entry, "fill"))
				ForgeCodec::DecodeColor(*fill, true, style.fillColor);
			if (const Json* opacity = Member(entry, "fillOpacity"))
				ForgeCodec::DecodeOpacity(*opacity, MapIconStyle::IconOpacitySteps,
					style.fillOpacity);
			if (const Json* border = Member(entry, "border"))
				ForgeCodec::DecodeColor(*border, true, style.borderColor);
			if (const Json* opacity = Member(entry, "borderOpacity"))
				ForgeCodec::DecodeOpacity(*opacity, MapIconStyle::IconOpacitySteps,
					style.borderOpacity);
			if (const Json* width = Member(entry, "borderWidth"))
				ForgeCodec::DecodeCount(*width, MapIcon::MinBorder, MapIcon::MaxBorder,
					style.borderWidth);
		}
		if (const Json* stored = Member(entry, "line")) {
			if (stored->is_string()) {
				std::string text = ForgeCodec::Lower(
					ForgeCodec::Trimmed(stored->get<std::string>()));
				for (unsigned int change = LineOff; change < LineChangeCount; change++)
					if (text.compare(LineKeys[change]) == 0)
						line = change;
			}
		}
		if (const Json* lineColor = Member(entry, "lineColor"))
			ForgeCodec::DecodeColor(*lineColor, false, style.lineColor);
		if (const Json* opacity = Member(entry, "lineOpacity"))
			ForgeCodec::DecodeOpacity(*opacity, MapIconStyle::LineOpacitySteps, style.lineOpacity);
	}
}
