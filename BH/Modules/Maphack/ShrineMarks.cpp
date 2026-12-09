#include "ShrineMarks.h"
#include "UnitMarks.h"

using ForgeCodec::Json;

namespace ShrineMarks {
	namespace {
		// In ShrineKind order. A colour is an entry of the game's palette.
		const struct {
			Named named;
			MapIcon::Icon icon;
			unsigned int size;
			unsigned int color;
		} Kinds[ShrineKind::KindCount] = {
			{ { "refilling", "Refilling", "Refills life and mana." }, MapIcon::Plus, 4, 0x9B },
			{ { "health", "Health", "Refills life." }, MapIcon::Plus, 4, 0x0A },
			{ { "mana", "Mana", "Refills mana." }, MapIcon::Plus, 4, 0x97 },
			{ { "armor", "Armor", "Doubles defense for a while." }, MapIcon::Diamond, 3, 0x20 },
			{ { "combat", "Combat", "Adds 200% to damage and attack rating for a while." },
				MapIcon::Diamond, 3, 0x60 },
			{ { "resistFire", "Resist fire", "Adds 75% to fire resistance for a while." },
				MapIcon::Diamond, 3, 0x0A },
			{ { "resistCold", "Resist cold", "Adds 75% to cold resistance for a while." },
				MapIcon::Diamond, 3, 0x97 },
			{ { "resistLightning", "Resist lightning",
				"Adds 75% to lightning resistance for a while." }, MapIcon::Diamond, 3, 0x6F },
			{ { "resistPoison", "Resist poison", "Adds 75% to poison resistance for a while." },
				MapIcon::Diamond, 3, 0x84 },
			{ { "skill", "Skill", "Adds 2 to all skills for a while." }, MapIcon::Star, 3, 0x6F },
			{ { "manaRecharge", "Mana recharge", "Adds 400% to mana regeneration for a while." },
				MapIcon::Diamond, 3, 0x9E },
			{ { "stamina", "Stamina", "Running costs no stamina for a while." },
				MapIcon::Diamond, 3, 0xE1 },
			{ { "experience", "Experience", "Adds 50% to experience gained for a while." },
				MapIcon::Star, 3, 0x84 },
			{ { "portal", "Portal", "Opens a portal to town." }, MapIcon::Circle, 4, 0x97 },
			{ { "gem", "Gem", "Upgrades a gem you are carrying, or drops one." },
				MapIcon::Circle, 4, 0x9B },
			{ { "fire", "Fire",
				"Halves the life of everything near it, you included, and throws fire." },
				MapIcon::Triangle, 4, 0x0A },
			{ { "monster", "Monster", "Makes the nearest monster a unique." },
				MapIcon::Circle, 4, 0x6C },
			{ { "exploding", "Exploding", "Throws exploding potions around itself." },
				MapIcon::Triangle, 4, 0x60 },
			{ { "poison", "Poison", "Throws poison gas potions around itself." },
				MapIcon::Triangle, 4, 0x84 },
		};

		ShrineKind::Kind Held(unsigned int kind) {
			return kind < ShrineKind::KindCount ? (ShrineKind::Kind)kind : ShrineKind::Refilling;
		}

		Json Encode(const MapIconStyle& style) {
			Json entry = Json::object();
			entry["icon"] = ForgeCodec::EncodeIcon(style.icon);
			entry["size"] = style.size;
			entry["fill"] = ForgeCodec::EncodeColor(style.fillColor);
			if (style.fillOpacity != Drawing::Opacity::Full)
				entry["fillOpacity"] = style.fillOpacity;
			entry["border"] = ForgeCodec::EncodeColor(style.borderColor);
			if (style.borderOpacity != Drawing::Opacity::Full)
				entry["borderOpacity"] = style.borderOpacity;
			entry["borderWidth"] = style.borderWidth;
			entry["line"] = style.line;
			entry["lineColor"] = ForgeCodec::EncodeColor(style.lineColor);
			if (style.lineOpacity != Drawing::Opacity::Full)
				entry["lineOpacity"] = style.lineOpacity;
			return entry;
		}

		void Decode(const Json& entry, MapIconStyle& style) {
			if (const Json* icon = UnitMarks::Member(entry, "icon"))
				ForgeCodec::DecodeIcon(*icon, style.icon);
			if (const Json* size = UnitMarks::Member(entry, "size"))
				ForgeCodec::DecodeCount(*size, MapIcon::MinSize, MapIcon::MaxSize, style.size);
			if (const Json* fill = UnitMarks::Member(entry, "fill"))
				ForgeCodec::DecodeColor(*fill, true, style.fillColor);
			if (const Json* opacity = UnitMarks::Member(entry, "fillOpacity"))
				ForgeCodec::DecodeOpacity(*opacity, MapIconStyle::IconOpacitySteps,
					style.fillOpacity);
			if (const Json* border = UnitMarks::Member(entry, "border"))
				ForgeCodec::DecodeColor(*border, true, style.borderColor);
			if (const Json* opacity = UnitMarks::Member(entry, "borderOpacity"))
				ForgeCodec::DecodeOpacity(*opacity, MapIconStyle::IconOpacitySteps,
					style.borderOpacity);
			if (const Json* width = UnitMarks::Member(entry, "borderWidth"))
				ForgeCodec::DecodeCount(*width, MapIcon::MinBorder, MapIcon::MaxBorder,
					style.borderWidth);
			const Json* line = UnitMarks::Member(entry, "line");
			if (line && line->is_boolean())
				style.line = line->get<bool>();
			if (const Json* lineColor = UnitMarks::Member(entry, "lineColor"))
				ForgeCodec::DecodeColor(*lineColor, false, style.lineColor);
			if (const Json* opacity = UnitMarks::Member(entry, "lineOpacity"))
				ForgeCodec::DecodeOpacity(*opacity, MapIconStyle::LineOpacitySteps,
					style.lineOpacity);
		}
	}

	const Named& NameOf(ShrineKind::Kind kind) {
		return Kinds[Held(kind)].named;
	}

	MapIconStyle StartingStyle(ShrineKind::Kind kind) {
		MapIconStyle style;
		style.icon = Kinds[Held(kind)].icon;
		style.size = Kinds[Held(kind)].size;
		style.fillColor = Kinds[Held(kind)].color;
		style.lineColor = Kinds[Held(kind)].color;
		return style;
	}

	int Find(const std::vector<Mark>& marks, unsigned int kind) {
		for (size_t i = 0; i < marks.size(); i++)
			if (marks[i].kind == kind)
				return (int)i;
		return -1;
	}

	unsigned int Add(std::vector<Mark>& marks, ShrineKind::Kind kind) {
		const int held = Find(marks, kind);
		if (held >= 0)
			return (unsigned int)held;
		size_t at = 0;
		while (at < marks.size() && marks[at].kind < (unsigned int)kind)
			at++;
		marks.insert(marks.begin() + at, Mark(kind));
		return (unsigned int)at;
	}

	std::vector<ShrineKind::Kind> Unmarked(const std::vector<Mark>& marks) {
		std::vector<ShrineKind::Kind> kinds;
		for (int kind = 0; kind < ShrineKind::KindCount; kind++)
			if (Find(marks, (unsigned int)kind) < 0)
				kinds.push_back((ShrineKind::Kind)kind);
		return kinds;
	}

	std::string ToJson(const std::vector<Mark>& marks) {
		Json held = Json::object();
		for (const Mark& mark : marks)
			if (mark.kind < ShrineKind::KindCount)
				held[Kinds[mark.kind].named.key] = Encode(mark.style);
		return held.dump();
	}

	bool FromJson(const std::string& text, std::vector<Mark>& marks) {
		marks.clear();
		const Json held = Json::parse(text, NULL, false);
		if (!held.is_object())
			return false;
		for (int kind = 0; kind < ShrineKind::KindCount; kind++) {
			const Json* entry = UnitMarks::Member(held, Kinds[kind].named.key);
			if (!entry || !entry->is_object())
				continue;
			Mark mark((ShrineKind::Kind)kind);
			Decode(*entry, mark.style);
			marks.push_back(mark);
		}
		return true;
	}
}
