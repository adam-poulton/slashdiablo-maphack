#include "ItemForgeCodec.h"
#include "../Forge/ForgeCodec.h"
#include "ConditionTree.h"
#include "DropSounds.h"

typedef ForgeCodec::Json Json;

namespace ItemForge {
	namespace {
		const char* const ChangeKeys[NameChangeCount] = {
			"colour", "prefix", "suffix", "around", "replace"
		};

		const char* const LineDrawn = "drawn";
		const char* const LineNone = "none";
		const char* const NotifyDefaultKey = "default";
		const char* const NotifyOffKey = "off";

		// No sound the game has is numbered past this.
		const unsigned int MaxSound = 0xFFFF;

		// The game's sounds by number, and a file by its key.
		Json EncodeSound(unsigned int sound) {
			std::string key = DropSounds::Key(sound);
			if (!key.empty())
				return key;
			return sound;
		}

		bool DecodeSound(const Json& stored, unsigned int& sound) {
			if (stored.is_string()) {
				unsigned int own = DropSounds::ByKey(ForgeCodec::Trimmed(stored.get<std::string>()));
				if (own == 0)
					return false;
				sound = own;
				return true;
			}
			return ForgeCodec::DecodeCount(stored, 0, MaxSound, sound);
		}

		const Json* Member(const Json& object, const char* key) {
			Json::const_iterator found = object.find(key);
			return found == object.end() ? NULL : &*found;
		}

		void ReadText(const Json& object, const char* key, std::string& text) {
			const Json* stored = Member(object, key);
			if (stored && stored->is_string())
				text = stored->get<std::string>();
		}

		void ReadFlag(const Json& object, const char* key, bool& flag) {
			const Json* stored = Member(object, key);
			if (stored && stored->is_boolean())
				flag = stored->get<bool>();
		}

		Json EncodeNotify(int notify) {
			if (notify == NotifyOff)
				return NotifyOffKey;
			if (notify == NotifyDefault)
				return NotifyDefaultKey;
			return notify;
		}

		bool DecodeNotify(const Json& stored, int& notify) {
			if (stored.is_string()) {
				std::string text = ForgeCodec::Lower(ForgeCodec::Trimmed(stored.get<std::string>()));
				if (text == NotifyOffKey) {
					notify = NotifyOff;
					return true;
				}
				if (text == NotifyDefaultKey) {
					notify = NotifyDefault;
					return true;
				}
				return false;
			}
			unsigned int color = 0;
			if (!ForgeCodec::DecodeCount(stored, 0, NotifyColors - 1, color))
				return false;
			notify = (int)color;
			return true;
		}

		void EncodeLook(const Look& look, unsigned int parts, Json& entry) {
			if (parts & Label)
				entry["label"] = look.label;
			// An opacity is written only where it is not full, so a look that
			// leaves them alone is written as it was before there were any.
			if (parts & Icon) {
				entry["icon"] = ForgeCodec::EncodeIcon(look.marker.icon);
				entry["size"] = look.marker.size;
				entry["fill"] = ForgeCodec::EncodeColor(look.marker.fillColor);
				if (look.marker.fillOpacity != Drawing::Opacity::Full)
					entry["fillOpacity"] = look.marker.fillOpacity;
				entry["border"] = ForgeCodec::EncodeColor(look.marker.borderColor);
				if (look.marker.borderOpacity != Drawing::Opacity::Full)
					entry["borderOpacity"] = look.marker.borderOpacity;
				entry["borderWidth"] = look.marker.borderWidth;
			}
			if (parts & Line) {
				entry["line"] = look.marker.line ? LineDrawn : LineNone;
				entry["lineColor"] = ForgeCodec::EncodeColor(look.marker.lineColor);
				if (look.marker.lineOpacity != Drawing::Opacity::Full)
					entry["lineOpacity"] = look.marker.lineOpacity;
			}
			if (parts & Notify)
				entry["notify"] = EncodeNotify(look.notify);
			if (parts & Sound)
				entry["sound"] = EncodeSound(look.sound);
			if (parts & PingLevel)
				entry["pingLevel"] = look.pingLevel;
			if (parts & NoTracking)
				entry["noTracking"] = look.noTracking;
		}

		// Reads what of a look the entry holds, and answers which parts those are.
		unsigned int DecodeLook(const Json& entry, Look& look) {
			unsigned int parts = 0;

			const Json* label = Member(entry, "label");
			if (label && label->is_string()) {
				look.label = label->get<std::string>();
				parts |= Label;
			}

			// The icon is what says its fields are here. The rest are read where
			// they are given and left as a new look has them where they are not.
			const Json* icon = Member(entry, "icon");
			if (icon && ForgeCodec::DecodeIcon(*icon, look.marker.icon)) {
				parts |= Icon;
				if (const Json* size = Member(entry, "size"))
					ForgeCodec::DecodeCount(*size, MapIcon::MinSize, MapIcon::MaxSize,
						look.marker.size);
				if (const Json* fill = Member(entry, "fill"))
					ForgeCodec::DecodeColor(*fill, true, look.marker.fillColor);
				if (const Json* opacity = Member(entry, "fillOpacity"))
					ForgeCodec::DecodeOpacity(*opacity, MapIconStyle::IconOpacitySteps,
						look.marker.fillOpacity);
				if (const Json* border = Member(entry, "border"))
					ForgeCodec::DecodeColor(*border, true, look.marker.borderColor);
				if (const Json* opacity = Member(entry, "borderOpacity"))
					ForgeCodec::DecodeOpacity(*opacity, MapIconStyle::IconOpacitySteps,
						look.marker.borderOpacity);
				if (const Json* width = Member(entry, "borderWidth"))
					ForgeCodec::DecodeCount(*width, MapIcon::MinBorder, MapIcon::MaxBorder,
						look.marker.borderWidth);
			}

			const Json* line = Member(entry, "line");
			if (line && line->is_string()) {
				std::string text = ForgeCodec::Lower(ForgeCodec::Trimmed(line->get<std::string>()));
				if (text == LineDrawn || text == LineNone) {
					look.marker.line = text == LineDrawn;
					parts |= Line;
					if (const Json* lineColor = Member(entry, "lineColor"))
						ForgeCodec::DecodeColor(*lineColor, false, look.marker.lineColor);
					if (const Json* opacity = Member(entry, "lineOpacity"))
						ForgeCodec::DecodeOpacity(*opacity, MapIconStyle::LineOpacitySteps,
							look.marker.lineOpacity);
				}
			}

			const Json* notify = Member(entry, "notify");
			if (notify && DecodeNotify(*notify, look.notify))
				parts |= Notify;

			const Json* sound = Member(entry, "sound");
			if (sound && DecodeSound(*sound, look.sound))
				parts |= Sound;

			const Json* pingLevel = Member(entry, "pingLevel");
			if (pingLevel && ForgeCodec::DecodeCount(*pingLevel, 0, MaxPingLevel, look.pingLevel))
				parts |= PingLevel;

			const Json* noTracking = Member(entry, "noTracking");
			if (noTracking && noTracking->is_boolean()) {
				look.noTracking = noTracking->get<bool>();
				parts |= NoTracking;
			}
			return parts;
		}

		Json Encode(const Tier& tier) {
			Json entry = Json::object();
			entry["name"] = tier.name;
			EncodeLook(tier.look, AllParts, entry);
			return entry;
		}

		Tier DecodeTier(const Json& entry) {
			Tier tier;
			ReadText(entry, "name", tier.name);
			DecodeLook(entry, tier.look);
			return tier;
		}

		Json Encode(const NamePart& part) {
			Json entry = Json::object();
			if (!part.name.empty())
				entry["name"] = part.name;
			if (!part.enabled)
				entry["enabled"] = false;
			if (!part.condition.empty())
				entry["condition"] = part.condition;
			entry["change"] = ChangeKeys[part.change < NameChangeCount ? part.change : Prefix];
			entry["text"] = part.text;
			if (!part.description.empty())
				entry["description"] = part.description;
			return entry;
		}

		NamePart DecodeNamePart(const Json& entry) {
			NamePart part;
			ReadText(entry, "name", part.name);
			ReadFlag(entry, "enabled", part.enabled);
			ReadText(entry, "condition", part.condition);
			std::string change;
			ReadText(entry, "change", change);
			change = ForgeCodec::Lower(ForgeCodec::Trimmed(change));
			for (unsigned int kind = 0; kind < NameChangeCount; kind++)
				if (change == ChangeKeys[kind])
					part.change = kind;
			ReadText(entry, "text", part.text);
			ReadText(entry, "description", part.description);
			return part;
		}

		Json Encode(const Rule& rule) {
			Json entry = Json::object();
			if (!rule.name.empty())
				entry["name"] = rule.name;
			if (!rule.enabled)
				entry["enabled"] = false;
			if (rule.locked)
				entry["locked"] = true;
			if (!rule.condition.empty())
				entry["condition"] = rule.condition;
			if (rule.hide)
				entry["hide"] = true;
			if (!rule.tier.empty())
				entry["tier"] = rule.tier;
			EncodeLook(rule.look, rule.tier.empty() ? (unsigned int)AllParts : rule.sets, entry);
			if (!rule.description.empty())
				entry["description"] = rule.description;
			if (rule.plainName)
				entry["plainName"] = true;
			return entry;
		}

		Rule DecodeRule(const Json& entry) {
			Rule rule;
			ReadText(entry, "name", rule.name);
			ReadFlag(entry, "enabled", rule.enabled);
			ReadFlag(entry, "locked", rule.locked);
			ReadText(entry, "condition", rule.condition);
			ReadFlag(entry, "hide", rule.hide);
			ReadText(entry, "tier", rule.tier);
			rule.sets = DecodeLook(entry, rule.look);
			ReadText(entry, "description", rule.description);
			ReadFlag(entry, "plainName", rule.plainName);
			return rule;
		}

		Json Encode(const Group& group) {
			Json entry = Json::object();
			entry["name"] = group.name;
			if (!group.enabled)
				entry["enabled"] = false;
			if (group.locked)
				entry["locked"] = true;
			Json rules = Json::array();
			for (const Rule& rule : group.rules)
				rules.push_back(Encode(rule));
			entry["rules"] = rules;
			return entry;
		}

		// One condition that asks what two do. Text that cannot be read is put
		// side by side as it is, which leaves the whole unreadable.
		std::string Both(const std::string& first, const std::string& second) {
			using ConditionTree::Node;
			Node a, b;
			if (!ConditionTree::Parse(first, a) || !ConditionTree::Parse(second, b))
				return first + " " + second;
			std::vector<Node> asked;
			for (const Node* each : { &a, &b }) {
				if (each->kind == Node::And)
					asked.insert(asked.end(), each->children.begin(), each->children.end());
				else
					asked.push_back(*each);
			}
			return ConditionTree::Print(asked.size() == 1 ? asked[0] : Node(Node::And, asked));
		}

		// A group once asked a condition of its own, of every rule in it. One
		// that a file still holds is asked by each of its rules instead.
		Group DecodeGroup(const Json& entry) {
			Group group;
			ReadText(entry, "name", group.name);
			ReadFlag(entry, "enabled", group.enabled);
			ReadFlag(entry, "locked", group.locked);
			std::string asked;
			ReadText(entry, "condition", asked);
			asked = ForgeCodec::Trimmed(asked);
			const Json* rules = Member(entry, "rules");
			if (rules && rules->is_array()) {
				for (const Json& rule : *rules) {
					if (!rule.is_object())
						continue;
					group.rules.push_back(DecodeRule(rule));
					if (!asked.empty())
						group.rules.back().condition = Both(asked, group.rules.back().condition);
				}
			}
			return group;
		}

		Json Encode(const TestItem& test) {
			Json entry = Json::object();
			if (!test.name.empty())
				entry["name"] = test.name;
			entry["item"] = test.item;
			return entry;
		}

		TestItem DecodeTestItem(const Json& entry) {
			TestItem test;
			ReadText(entry, "name", test.name);
			ReadText(entry, "item", test.item);
			return test;
		}

		template <typename T>
		std::string ListToJson(const std::vector<T>& list) {
			Json array = Json::array();
			for (const T& entry : list)
				array.push_back(Encode(entry));
			// A label or a name is whatever was typed, which need not be UTF-8.
			return array.dump(-1, ' ', false, Json::error_handler_t::replace);
		}

		template <typename T, typename DecodeOne>
		bool ListFromJson(const std::string& text, std::vector<T>& list, DecodeOne decode) {
			list.clear();
			Json parsed = Json::parse(text, NULL, false);
			if (!parsed.is_array())
				return false;
			for (const Json& entry : parsed)
				if (entry.is_object())
					list.push_back(decode(entry));
			return true;
		}
	}

	std::string TiersToJson(const std::vector<Tier>& tiers) {
		return ListToJson(tiers);
	}

	bool TiersFromJson(const std::string& text, std::vector<Tier>& tiers) {
		return ListFromJson(text, tiers, DecodeTier);
	}

	std::string NamePartsToJson(const std::vector<NamePart>& parts) {
		return ListToJson(parts);
	}

	bool NamePartsFromJson(const std::string& text, std::vector<NamePart>& parts) {
		return ListFromJson(text, parts, DecodeNamePart);
	}

	std::string GroupsToJson(const std::vector<Group>& groups) {
		return ListToJson(groups);
	}

	bool GroupsFromJson(const std::string& text, std::vector<Group>& groups) {
		return ListFromJson(text, groups, DecodeGroup);
	}

	std::string TestItemsToJson(const std::vector<TestItem>& items) {
		return ListToJson(items);
	}

	bool TestItemsFromJson(const std::string& text, std::vector<TestItem>& items) {
		return ListFromJson(text, items, DecodeTestItem);
	}
}
