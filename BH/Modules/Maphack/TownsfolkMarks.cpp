#include "TownsfolkMarks.h"
#include <algorithm>
#include "../Tracking/HudStyle.h"

using ForgeCodec::Json;

namespace TownsfolkMarks {
	namespace {
		const char* const PlaceLabels[PlaceCount] = {
			"More than one act", "Act 1", "Act 2", "Act 3", "Act 4", "Act 5",
		};

		const char* const NameKeys[NameChangeCount] = { "", "hidden", "shown" };

		// The palette entry nearest the off-white D2Client asks for, F4F4F4
		// (0x5F126), which is the same one in every act's palette.
		const unsigned int GameMarkerColor = 0x20;

		// How far above a unit's point the game writes its name.
		const int GameNameRise = 10;

		const MapIconStyle& GameMarker() {
			static const MapIconStyle style = UnitMarks::CrossStyle(GameMarkerColor);
			return style;
		}

		// The rows a shape covers above the row of its centre. A shape covers the
		// same ones whatever its border.
		int RowsAbove(const MapIconStyle& style) {
			static const std::vector<int> above = [] {
				std::vector<int> rows;
				for (int icon = 0; icon < MapIcon::IconCount; icon++)
					for (unsigned int size = 0; size <= MapIcon::MaxSize; size++)
						rows.push_back(-MapIcon::Extent(
							MapIcon::Rasterize((MapIcon::Icon)icon, size, 0)).y);
				return rows;
			}();
			const unsigned int size = (std::min)(style.size, MapIcon::MaxSize);
			return above[style.Icon() * (MapIcon::MaxSize + 1) + size];
		}

		bool DecodeNamed(const Json& stored, const std::vector<std::string>& names,
				unsigned int& index) {
			if (!stored.is_string())
				return false;
			const std::string text = ForgeCodec::Lower(
				ForgeCodec::Trimmed(stored.get<std::string>()));
			for (unsigned int i = 0; i < names.size(); i++) {
				if (!names[i].empty() && ForgeCodec::Lower(names[i]) == text) {
					index = i;
					return true;
				}
			}
			return false;
		}

		Json Encode(const Change& change) {
			Json entry = Json::object();
			change.UnitMarks::Change::Encode(entry);
			if (change.name != NameUnchanged)
				entry["name"] = NameKeys[change.name];
			if (change.nameColor > 0)
				entry["nameColor"] =
					ForgeCodec::Lower(HudStyle::ColorNames()[change.nameColor - 1]);
			return entry;
		}

		Change Decode(const Json& entry) {
			Change change;
			change.UnitMarks::Change::Decode(entry);
			if (const Json* name = UnitMarks::Member(entry, "name"))
				DecodeNamed(*name, std::vector<std::string>(NameKeys, NameKeys + NameChangeCount),
					change.name);
			unsigned int color = 0;
			if (const Json* nameColor = UnitMarks::Member(entry, "nameColor"))
				if (DecodeNamed(*nameColor, HudStyle::ColorNames(), color))
					change.nameColor = color + 1;
			change.Normalize();
			return change;
		}
	}

	const char* PlaceLabel(Place place) {
		return PlaceLabels[place < PlaceCount ? place : SeveralActs];
	}

	const std::vector<Person>& People() {
		static const std::vector<Person> people = {
			{ "cain", "Deckard Cain", SeveralActs, "In Tristram, and in the town of every act.",
				{ 146, 244, 245, 246, 265, 520 } },
			{ "meshif", "Meshif", SeveralActs, "In Lut Gholein and the Kurast Docks.", { 210, 264 } },
			{ "tyrael", "Tyrael", SeveralActs,
				"In Duriel's Lair, the Pandemonium Fortress and the Worldstone Chamber.",
				{ 251, 367, 521 } },
			{ "warriv", "Warriv", SeveralActs, "In the Rogue Encampment and Lut Gholein.",
				{ 155, 175 } },

			{ "akara", "Akara", ActOne, "In the Rogue Encampment.", { 148 } },
			{ "charsi", "Charsi", ActOne, "In the Rogue Encampment.", { 154 } },
			{ "flavie", "Flavie", ActOne, "Where the Blood Moor meets the Cold Plains.", { 266 } },
			{ "gheed", "Gheed", ActOne, "In the Rogue Encampment.", { 147 } },
			{ "kashya", "Kashya", ActOne, "In the Rogue Encampment.", { 150 } },

			{ "atma", "Atma", ActTwo, "In Lut Gholein.", { 176 } },
			{ "drognan", "Drognan", ActTwo, "In Lut Gholein.", { 177 } },
			{ "elzix", "Elzix", ActTwo, "In Lut Gholein.", { 199 } },
			{ "fara", "Fara", ActTwo, "In Lut Gholein.", { 178 } },
			{ "geglash", "Geglash", ActTwo, "In Lut Gholein.", { 200 } },
			{ "greiz", "Greiz", ActTwo, "In Lut Gholein.", { 198 } },
			{ "jerhyn", "Jerhyn", ActTwo, "In Lut Gholein, by the palace.", { 201 } },
			{ "kaelan", "Kaelan", ActTwo, "In Lut Gholein, by the palace.", { 331 } },
			{ "lysander", "Lysander", ActTwo, "In Lut Gholein.", { 202 } },

			{ "alkor", "Alkor", ActThree, "In the Kurast Docks.", { 254 } },
			{ "asheara", "Asheara", ActThree, "In the Kurast Docks.", { 252 } },
			{ "hratli", "Hratli", ActThree, "In the Kurast Docks.", { 253 } },
			{ "natalya", "Natalya", ActThree, "In the Kurast Docks.", { 297 } },
			{ "ormus", "Ormus", ActThree, "In the Kurast Docks.", { 255 } },

			{ "hadriel", "Hadriel", ActFour, "In the River of Flame.", { 408 } },
			{ "halbu", "Halbu", ActFour, "In the Pandemonium Fortress.", { 257 } },
			{ "izual", "Izual", ActFour, "His spirit, once he has been slain.", { 406 } },
			{ "jamella", "Jamella", ActFour, "In the Pandemonium Fortress.", { 405 } },

			{ "anya", "Anya", ActFive, "In Harrogath, and frozen in the Frozen River.", { 512, 527 } },
			{ "larzuk", "Larzuk", ActFive, "In Harrogath.", { 511 } },
			{ "malah", "Malah", ActFive, "In Harrogath.", { 513 } },
			{ "nihlathak", "Nihlathak", ActFive, "In Harrogath, until Anya is rescued.", { 514 } },
			{ "qual-kehk", "Qual-Kehk", ActFive, "In Harrogath.", { 515 } },
		};
		return people;
	}

	int PersonOf(unsigned int txtId) {
		const std::vector<Person>& people = People();
		for (size_t i = 0; i < people.size(); i++)
			for (unsigned int id : people[i].ids)
				if (id == txtId)
					return (int)i;
		return -1;
	}

	Mark::Mark() : style(GameMarker()), named(true), nameColor(Gold) {
	}

	bool Change::operator==(const Change& other) const {
		return UnitMarks::Change::operator==(other) && name == other.name &&
			nameColor == other.nameColor;
	}

	void Change::Normalize() {
		UnitMarks::Change::Normalize();
		if (name >= NameChangeCount)
			name = NameUnchanged;
		if (nameColor > HudStyle::ColorNames().size())
			nameColor = 0;
	}

	Mark Change::Over(const Mark& everyone) const {
		Mark mark = everyone;
		Apply(mark.style);
		if (name != NameUnchanged)
			mark.named = name == NameShown;
		if (nameColor > 0)
			mark.nameColor = nameColor - 1;
		return mark;
	}

	std::string ToJson(const std::vector<Change>& changes) {
		const std::vector<Person>& people = People();
		Json held = Json::object();
		for (size_t i = 0; i < people.size() && i < changes.size(); i++)
			if (changes[i] != Change())
				held[people[i].key] = Encode(changes[i]);
		return held.dump();
	}

	bool FromJson(const std::string& text, std::vector<Change>& changes) {
		const std::vector<Person>& people = People();
		changes.assign(people.size(), Change());
		const Json held = Json::parse(text, NULL, false);
		if (!held.is_object())
			return false;
		for (size_t i = 0; i < people.size(); i++) {
			const Json* entry = UnitMarks::Member(held, people[i].key);
			if (entry && entry->is_object())
				changes[i] = Decode(*entry);
		}
		return true;
	}

	int NameRise(const MapIconStyle& style) {
		return GameNameRise + (std::max)(0, RowsAbove(style) - RowsAbove(GameMarker()));
	}
}
