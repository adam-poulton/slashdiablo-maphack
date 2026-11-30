#include "ItemForgeImport.h"
#include <sstream>
#include <vector>
#include "ItemFilter.h"

namespace ItemForge {
	namespace {
		const char* const LineStart = "ItemDisplay[";
		const char* const NameToken = "%NAME%";

		// The squares the older filter's colours draw, as marker sizes: its border
		// and map boxes are 8 pixels across, its dot 4 and its pixel 2.
		const unsigned int BoxSize = 4;
		const unsigned int DotSize = 2;
		const unsigned int PixelSize = 1;

		std::string Trimmed(const std::string& text) {
			size_t start = text.find_first_not_of(" \t\r\n");
			if (start == std::string::npos)
				return std::string();
			size_t end = text.find_last_not_of(" \t\r\n");
			return text.substr(start, end - start + 1);
		}

		bool Fail(std::string* error, const char* why) {
			if (error)
				*error = why;
			return false;
		}

		bool IsColor(int color) {
			return color >= 0 && color < (int)MapIcon::PaletteSize;
		}

		// The condition with each alias it names written out, bracketed, as the
		// filter does when it reads the file.
		std::string Expanded(const std::string& condition,
				const std::map<std::string, std::string>& aliases) {
			std::stringstream words(condition);
			std::string word, expanded;
			while (words >> word) {
				std::map<std::string, std::string>::const_iterator alias = aliases.find(word);
				if (!expanded.empty())
					expanded += " ";
				expanded += alias == aliases.end() ? word : "(" + Trimmed(alias->second) + ")";
			}
			return expanded;
		}

		// What the line's colours draw, as one marker. The older filter stacks
		// its boxes; the outermost one is the marker's shape and the next one in
		// is its fill.
		void ReadMarker(const Action& action, MapIconStyle& marker) {
			marker = Look().marker;
			if (IsColor(action.borderColor) || IsColor(action.colorOnMap)) {
				marker.icon = MapIcon::Square;
				marker.size = BoxSize;
				bool both = IsColor(action.borderColor) && IsColor(action.colorOnMap) &&
					action.borderColor != action.colorOnMap;
				marker.fillColor = IsColor(action.colorOnMap) ? action.colorOnMap :
					action.borderColor;
				marker.borderColor = both ? action.borderColor : MapIcon::NoColor;
			} else if (IsColor(action.dotColor)) {
				marker.icon = MapIcon::Square;
				marker.size = DotSize;
				marker.fillColor = action.dotColor;
				marker.borderColor = MapIcon::NoColor;
			} else if (IsColor(action.pxColor)) {
				marker.icon = MapIcon::Square;
				marker.size = PixelSize;
				marker.fillColor = action.pxColor;
				marker.borderColor = MapIcon::NoColor;
			}
			if (IsColor(action.lineColor)) {
				marker.line = true;
				marker.lineColor = action.lineColor;
			}
		}

		bool HasMapColor(const Action& action) {
			return IsColor(action.borderColor) || IsColor(action.colorOnMap) ||
				IsColor(action.dotColor) || IsColor(action.pxColor) || IsColor(action.lineColor);
		}

		// A line that carries on, as what it does to the name. False where it
		// writes on both sides of the name at once, which no one name part does.
		bool ReadNameChange(const std::string& text, NamePart& part) {
			const std::string token = NameToken;
			size_t at = text.find(token);
			if (at == std::string::npos) {
				part.change = Replace;
				part.text = text;
				return true;
			}
			if (text.find(token, at + token.length()) != std::string::npos)
				return false;

			std::string before = text.substr(0, at);
			std::string after = text.substr(at + token.length());
			if (!before.empty() && !after.empty())
				return false;

			// A colour and nothing else ahead of the name is the name's colour.
			if (after.empty() && before.length() > 2 && before[0] == '%' &&
					before[before.length() - 1] == '%') {
				std::string color = before.substr(1, before.length() - 2);
				const std::vector<std::string>& colors = ColorNames();
				for (const std::string& known : colors) {
					if (known == color) {
						part.change = Colour;
						part.text = color;
						return true;
					}
				}
			}
			part.change = after.empty() ? Prefix : Suffix;
			part.text = after.empty() ? before : after;
			return true;
		}

		bool SameBut(const Look& one, const Look& other, unsigned int parts) {
			Look laid = one;
			CopyParts(other, parts, laid);
			return laid == other;
		}
	}

	bool ImportLine(const std::string& line, const Filter& filter,
			const std::map<std::string, std::string>& aliases, Imported& imported,
			std::string* error) {
		std::string text = Trimmed(line);
		const std::string start = LineStart;
		if (text.compare(0, start.length(), start) != 0)
			return Fail(error, "Not an ItemDisplay line: it starts ItemDisplay[");
		size_t closes = text.find("]:");
		if (closes == std::string::npos)
			return Fail(error, "Not an ItemDisplay line: nothing follows its condition");

		std::string condition = Expanded(text.substr(start.length(), closes - start.length()),
			aliases);
		std::string does = text.substr(closes + 2);
		size_t comment = does.find("//");
		if (comment != std::string::npos)
			does = does.substr(0, comment);
		does = Trimmed(does);

		// Read as the filter reads it, which takes each thing the line does out
		// of its text and leaves what the item is to be called.
		Action action;
		std::string held = does;
		BuildAction(&held, &action);
		std::string label = Trimmed(action.name);
		bool named = !without_invis_chars(action.name).empty();
		bool described = !without_invis_chars(action.description).empty();

		if (!action.stopProcessing) {
			if (HasMapColor(action))
				return Fail(error, "A line that carries on cannot mark the map: "
					"take %CONTINUE% out and make it a rule");
			NamePart part;
			part.condition = condition;
			if (!ReadNameChange(label, part))
				return Fail(error, "It writes on both sides of the name: "
					"add it as two name parts, one for each side");
			if (described)
				part.description = Trimmed(action.description);
			imported = Imported();
			imported.kind = Imported::IsNamePart;
			imported.part = part;
			return true;
		}

		Rule rule;
		rule.enabled = false;
		rule.condition = condition;
		// A line that says nothing at all about an item is a line to hide it.
		rule.hide = !named && !described && !HasMapColor(action);
		if (described)
			rule.description = Trimmed(action.description);

		Look look;
		look.label = named ? label : std::string(NameToken);
		ReadMarker(action, look.marker);
		look.notify = action.notifyColor == DEAD_COLOR ? NotifyOff :
			(action.notifyColor >= 0 && action.notifyColor < (int)NotifyColors) ?
				action.notifyColor : NotifyDefault;
		look.pingLevel = action.pingLevel > MaxPingLevel ? MaxPingLevel : action.pingLevel;
		look.noTracking = action.noTracking;

		rule.look = look;
		rule.sets = AllParts;
		if (!rule.hide) {
			// A line has no sound to give, so a tier's sound is no bar to the
			// rule joining it, and is the rule's to take.
			for (const Tier& tier : filter.tiers) {
				if (!SameBut(tier.look, look, Label | Sound))
					continue;
				rule.tier = tier.name;
				rule.sets = tier.look.label == look.label ? 0 : (unsigned int)Label;
				break;
			}
		}

		imported = Imported();
		imported.kind = Imported::IsRule;
		imported.rule = rule;
		return true;
	}
}
