#include "StatHelp.h"
#include "../../StatDescriptions.h"
#include "../../TableReader.h"

namespace StatHelp {
	namespace {
		struct Brief {
			const char* stat;
			const char* help;
		};

		// Stats the game has no words for. One whose use is not certain is left
		// out, and goes undescribed.
		const Brief kBriefs[] = {
			{ "statpts", "Unspent stat points" },
			{ "newskills", "Unspent skill points" },
			{ "hitpoints", "Current life" },
			{ "mana", "Current mana" },
			{ "stamina", "Current stamina" },
			{ "level", "Character level" },
			{ "experience", "Character experience" },
			{ "gold", "Gold carried" },
			{ "goldbank", "Gold in the stash" },
			{ "coldlength", "Cold duration in frames, 25 a second" },
			{ "poisonlength", "Poison duration in frames, 25 a second" },
			{ "quantity", "Quantity in the stack" },
			{ "durability", "Current durability" },
			{ "maxdurability", "Maximum durability" },
			{ "item_nonclassskill", "to a skill, for any class" },
			{ "item_singleskill", "to a skill, for its own class only" },
			{ "item_numsockets", "Number of sockets" },
			{ "item_extrablood", "Extra blood from monsters hit" },
			{ "item_throw_mindamage", "Minimum throwing damage" },
			{ "item_throw_maxdamage", "Maximum throwing damage" },
			{ "curse_resistance", "Curse duration reduction from Fade" },
			{ "thorns_percent", "Damage returned by Thorns" },
			{ "bonearmor", "Damage Bone Armor can still absorb" },
			{ "bonearmormax", "Damage Bone Armor can absorb in total" },
			{ "skill_pierce", "Chance to pierce from the Pierce skill" },
			{ "skill_armor_percent", "Defense bonus from skills" },
			{ "progressive_damage", "Tiger Strike charges" },
			{ "progressive_steal", "Cobra Strike charges" },
			{ "progressive_other", "Phoenix Strike charges" },
			{ "progressive_fire", "Fists of Fire charges" },
			{ "progressive_cold", "Blades of Ice charges" },
			{ "progressive_lightning", "Claws of Thunder charges" },
			{ "passive_critical_strike", "Chance of Critical Strike" },
			{ "passive_dodge", "Chance to Dodge" },
			{ "passive_avoid", "Chance to Avoid" },
			{ "passive_evade", "Chance to Evade" },
			{ "passive_warmth", "Mana regeneration from Warmth" },
			{ "passive_mastery_melee_th", "Attack rating from a melee weapon mastery" },
			{ "passive_mastery_melee_dmg", "Damage from a melee weapon mastery" },
			{ "passive_mastery_melee_crit", "Critical hit chance from a melee weapon mastery" },
			{ "passive_mastery_throw_th", "Attack rating from Throwing Mastery" },
			{ "passive_mastery_throw_dmg", "Damage from Throwing Mastery" },
			{ "passive_mastery_throw_crit", "Critical hit chance from Throwing Mastery" },
			{ "passive_weaponblock", "Chance to block from Weapon Block" },
			{ "passive_summon_resist", "Minion resistances from Summon Resist" },
		};

		// The game's text with what it fills in shown as something to read: a
		// number as #, and the name of a skill, the only name a stat has, as
		// [skill].
		std::string Readable(const std::string& text) {
			std::string readable;
			for (size_t i = 0; i < text.length(); i++) {
				const char next = text[i] == '%' && i + 1 < text.length() ? text[i + 1] : '\0';
				if (next == 'd')
					readable += '#';
				else if (next == 's')
					readable += "[skill]";
				else if (next == '%')
					readable += '%';
				else {
					readable += text[i];
					continue;
				}
				i++;
			}
			return readable;
		}
	}

	std::string For(const std::string& stat) {
		JSONObject* row = Tables::ItemStatCost.findEntry("Stat", stat);
		if (!row)
			return "";
		const std::string text = StatDescriptions::GetString(row->getString("descstrpos"));
		if (!text.empty())
			return Readable(text);
		for (const Brief& each : kBriefs)
			if (stat == each.stat)
				return each.help;
		return "";
	}
}
