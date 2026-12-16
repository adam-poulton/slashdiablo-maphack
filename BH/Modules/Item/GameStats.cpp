#include "GameStats.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <mutex>
#include "StatHelp.h"
#include "../Codex/StatVocabulary.h"
#include "../../StatDescriptions.h"
#include "../../StringUtil.h"
#include "../../TableReader.h"

using LabelTokens::StatEntry;

namespace GameStats {
	namespace {
		// What the tables word a stat by is the same for the stat itself, for the
		// one that grants it by character level and for the one that does by time
		// of day. Their names tell them apart.
		enum Grant { Outright, ByLevel, ByTime, GrantCount };

		struct Named {
			const char* stat;
			const char* label;
			bool granted;			// whether anything in the game grants it
		};

		// Stats worded as another is: the damage of a weapon held in both hands,
		// and those no property or skill grants, whose place passive_fire_pierce
		// and the like have.
		const Named Renamed[] = {
			{ "secondary_mindamage", "Minimum Two-Handed Damage", true },
			{ "secondary_maxdamage", "Maximum Two-Handed Damage", true },
			{ "item_pierce_cold", "Enemy Cold Resistance (unused)", false },
			{ "item_pierce_fire", "Enemy Fire Resistance (unused)", false },
			{ "item_pierce_ltng", "Enemy Lightning Resistance (unused)", false },
			{ "item_pierce_pois", "Enemy Poison Resistance (unused)", false },
		};

		struct Called {
			const char* stat;
			const char* also;
		};

		// What players call a stat that the game has other words for.
		const Called Nicknames[] = {
			{ "lifedrainmindam", "life leech" },
			{ "manadrainmindam", "mana leech" },
			{ "item_magicbonus", "magic find mf" },
			{ "item_find_magic_perlevel", "magic find mf" },
			{ "item_goldbonus", "gold find gf" },
			{ "item_find_gold_perlevel", "gold find gf" },
			{ "damageresist", "physical resist" },
		};

		const Named* RenamedStat(const std::string& stat) {
			for (const Named& named : Renamed)
				if (stat == named.stat)
					return &named;
			return NULL;
		}

		struct Stats {
			std::vector<StatEntry> all;
			std::vector<StatEntry> offered[2];		// by Holder, in the order of their labels
			std::map<int, int> scales;				// of those that have one
		};

		bool EndsIn(const std::string& text, const std::string& end) {
			return text.length() >= end.length() &&
				text.compare(text.length() - end.length(), end.length(), end) == 0;
		}

		Grant GrantOf(const std::string& stat) {
			return EndsIn(stat, "_perlevel") ? ByLevel : EndsIn(stat, "_bytime") ? ByTime : Outright;
		}

		int Number(JSONObject* row, const char* column) {
			return std::atoi(row->getString(column).c_str());
		}

		// A stat granted by level is held as how much so many levels come to: eight
		// of them, or two for attack rating.
		std::string Granted(const std::string& label, Grant grant, JSONObject* row) {
			switch (grant) {
			case ByLevel: {
				const int levels = 1 << Number(row, "op param");
				return label + (levels == 1 ? std::string(" per level") :
					" per " + std::to_string(levels) + " levels");
			}
			case ByTime:
				return label + " by time of day";
			default:
				return label;
			}
		}

		void Read(Stats& stats) {
			// Worded a grant at a time, so that a label is told apart from the
			// others of its grant only.
			std::vector<std::string> names[GrantCount];
			for (int i = 0; i < Tables::ItemStatCost.size(); i++) {
				JSONObject* row = Tables::ItemStatCost.entryAt(i);
				if (row && !row->getString("Stat").empty() && !row->getString("ID").empty()) {
					const std::string name = row->getString("Stat");
					names[GrantOf(name)].push_back(name);
				}
			}

			std::map<std::string, unsigned int> alike;
			for (int grant = 0; grant < GrantCount; grant++) {
				for (const StatVocabulary::Entry& worded :
						StatVocabulary::Worded(names[grant], false)) {
					JSONObject* row = Tables::ItemStatCost.findEntry("Stat", worded.stat);
					StatEntry each = { Number(row, "ID"), worded.label, worded.stat,
						StatHelp::For(worded.stat) };
					if (const Named* named = RenamedStat(worded.stat))
						each.label = named->label;
					for (const Called& called : Nicknames)
						if (worded.stat == called.stat)
							each.also = called.also;
					if (each.label == each.stat && !each.help.empty())
						each.label = each.help;
					if (each.label != each.stat) {
						each.label = Granted(each.label, (Grant)grant, row);
						each.label[0] = (char)std::toupper((unsigned char)each.label[0]);
					}
					alike[ToLower(each.label)]++;
					stats.all.push_back(each);
					if (const int shift = Number(row, "ValShift"))
						stats.scales[each.number] = 1 << shift;
				}
			}

			std::stable_sort(stats.all.begin(), stats.all.end(),
				[](const StatEntry& one, const StatEntry& two) { return one.number < two.number; });
			for (StatEntry& each : stats.all) {
				const bool worded = each.label != each.stat;
				if (alike[ToLower(each.label)] > 1)
					each.label += " (" + each.stat + ")";

				JSONObject* row = Tables::ItemStatCost.findEntry("Stat", each.stat);
				const Grant grant = GrantOf(each.stat);
				const Named* named = RenamedStat(each.stat);
				// No item of the game's is granted anything by time of day.
				if (!worded || grant == ByTime || (named && !named->granted) ||
						Number(row, "Save Param Bits") > 0)
					continue;
				// An item is saved with each stat it has.
				if (Number(row, "Save Bits") > 0)
					stats.offered[OfItem].push_back(each);
				if (grant == Outright && Number(row, "itemspecific") == 0)
					stats.offered[OfCharacter].push_back(each);
			}
			for (std::vector<StatEntry>& offered : stats.offered)
				std::stable_sort(offered.begin(), offered.end(),
					[](const StatEntry& one, const StatEntry& two) {
						return ToLower(one.label) < ToLower(two.label);
					});
		}

		const Stats& Known() {
			static std::mutex lock;
			static const Stats none;
			static Stats stats;
			std::lock_guard<std::mutex> held(lock);
			if (stats.all.empty()) {
				if (!StatDescriptions::IsInitialized() || Tables::ItemStatCost.size() == 0)
					return none;
				Read(stats);
			}
			return stats;
		}
	}

	const std::vector<StatEntry>& All() {
		return Known().all;
	}

	std::vector<const StatEntry*> Matching(const std::string& typed, Holder holder) {
		const Stats& stats = Known();
		const bool number = !typed.empty() && std::all_of(typed.begin(), typed.end(),
			[](unsigned char c) { return std::isdigit(c) != 0; });
		return LabelTokens::MatchingStats(typed, number ? stats.all : stats.offered[holder]);
	}

	std::string Label(int number) {
		for (const StatEntry& each : All())
			if (each.number == number)
				return each.label;
		return std::string();
	}

	int Scale(int number) {
		const Stats& stats = Known();
		std::map<int, int>::const_iterator found = stats.scales.find(number);
		return found == stats.scales.end() ? 1 : found->second;
	}
}
