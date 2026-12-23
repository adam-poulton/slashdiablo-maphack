#include "HideGuard.h"
#include <algorithm>
#include <set>
#include <utility>
#include "ConditionRows.h"
#include "ItemFilter.h"
#include "TestItems.h"

namespace HideGuard {
	namespace {
		// The highest treasure class of weapons and armour. A base is in the class
		// its level comes to, rounded up to a multiple of three.
		const unsigned int HighClass = 87;

		// How many of those lost a line names.
		const size_t Named = 2;

		struct Words {
			const char* one;
			const char* many;
			const char* every;
		};

		const Words KindWords[KindCount] = {
			{ "rune", "runes", "rune" },
			{ "TC87 unique", "TC87 uniques", "TC87 unique" },
			{ "unique", "uniques", "unique" },
			{ "set item", "set items", "set item" },
			{ "charm", "charms", "charm" },
			{ "jewel, ring or amulet", "jewels, rings and amulets", "jewel, ring and amulet" },
			{ "key, organ or token", "keys, organs and tokens", "key, organ and token" },
			{ "kind of item", "kinds of item", "kind of item" },
		};

		// The Pandemonium keys, the organs, the essences and the token they make.
		const char* const TokenCodes[] = { "pk1", "pk2", "pk3", "dhn", "bey", "mbr", "tes",
			"ceh", "bet", "fed", "toa" };

		typedef std::pair<std::string, unsigned int> CodeAndQuality;

		bool IsGear(const ItemAttributes& base) {
			return (base.flags & (ITEM_GROUP_ALLARMOR | ITEM_GROUP_ALLWEAPON)) != 0;
		}

		bool IsHighClass(const ItemAttributes& base) {
			return IsGear(base) && (base.qualityLevel + 2u) / 3 * 3 == HighClass;
		}

		bool IsToken(const std::string& code) {
			return std::find(std::begin(TokenCodes), std::end(TokenCodes), code) !=
				std::end(TokenCodes);
		}

		class Maker {
			public:
				explicit Maker(const std::map<std::string, ItemAttributes*>& bases) : bases(bases) {}

				const ItemAttributes* Base(const std::string& code) const {
					std::map<std::string, ItemAttributes*>::const_iterator found = bases.find(code);
					return found == bases.end() ? NULL : found->second;
				}

				// An item said in a condition's grammar. One of a base the tables do not
				// hold stands for nothing, and is left out. One with no name goes by its
				// base's.
				void Add(unsigned int kind, bool prized, const std::string& item,
						const std::string& name = std::string()) {
					Probe probe;
					probe.sample.reset(new ItemSample::Sample(ConditionRows::Read(item),
						[this](const std::string& code) {
							return const_cast<ItemAttributes*>(Base(code));
						}));
					if (!probe.sample->Known())
						return;
					probe.kind = kind;
					probe.prized = prized;
					probe.name = name.empty() ? probe.sample->Name() : name;
					probes.push_back(std::move(probe));
				}

				std::vector<Probe> probes;

			private:
				const std::map<std::string, ItemAttributes*>& bases;
		};

		// A unique as it drops, of a level it can drop at.
		std::string UniqueItem(const std::string& code, int level) {
			return code + " UNI !ID ILVL=" +
				std::to_string((std::max)(level, (int)ItemSample::DefaultLevel));
		}

		void AddPlain(Maker& maker, const std::string& code, const ItemAttributes& base,
				const std::set<CodeAndQuality>& ranked) {
			ItemAttributes* row = const_cast<ItemAttributes*>(&base);
			if (IsRune(row)) {
				maker.Add(Runes, ranked.count({ code, ConditionRows::AnyQuality }) > 0, code);
			} else if (IsToken(code)) {
				maker.Add(Tokens, true, code);
			} else if (code == "cm1" || code == "cm2" || code == "cm3") {
				maker.Add(Charms, true, code + " MAG !ID");
			} else if (code == "jew" || code == "rin" || code == "amu") {
				const std::string sort = code == "jew" ? "jewels" : code == "rin" ? "rings" : "amulets";
				maker.Add(Jewelry, true, code + " RARE !ID", "rare " + sort);
				maker.Add(Jewelry, true, code + " MAG !ID", "magic " + sort);
			} else if (IsGear(base)) {
				for (const char* sort : { " NMAG", " NMAG ETH", " MAG !ID", " RARE !ID" })
					maker.Add(Others, false, code + sort);
			} else if (base.category != "ques" && base.category != "body") {
				// Neither quest items nor the parts of a body the tables have rows for
				// are things that drop to be found.
				maker.Add(Others, false, code);
			}
		}

		// Names as they are said in a row: "a, b and c".
		std::string InARow(const std::vector<std::string>& names) {
			std::string said;
			for (size_t i = 0; i < names.size(); i++)
				said += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
			return said;
		}

		// How many of a kind are lost: "every rune", "12 runes". The jewelry there is
		// comes to a few sorts, each of which is said by name instead.
		std::vector<std::string> HowMany(const Losses& losses, unsigned int kind) {
			const Losses::OfKind& of = losses.kinds[kind];
			const Words& words = KindWords[kind];
			// Others only beside what they are other than.
			const bool besides = kind == Uniques ? losses.kinds[HighUniques].lost > 0 :
				kind == Others && of.lost < losses.Lost();
			const std::string other = besides ? "other " : "";
			if (of.lost == of.shown && of.lost > Named && kind != Others)
				return { "every " + other + words.every };
			if (kind == Jewelry)
				return of.names;
			return { std::to_string(of.lost) + " " + other + (of.lost == 1 ? words.one : words.many) };
		}

		Losses WeighThose(const std::vector<Probe>& probes, const std::vector<Judged>& before,
				const std::vector<Judged>& after, const Judged* only) {
			// By what hides them: how many of those lost are prized, and how many
			// there are.
			typedef std::pair<unsigned int, unsigned int> Toll;
			std::map<std::pair<int, int>, Toll> tolls;

			Losses losses;
			const size_t count = (std::min)(probes.size(), (std::min)(before.size(), after.size()));
			for (int prized = 1; prized >= 0; prized--) {
				for (size_t i = 0; i < count; i++) {
					if (probes[i].prized != (prized == 1) || before[i].hidden)
						continue;
					Losses::OfKind& kind = losses.kinds[probes[i].kind];
					kind.shown++;
					if (!after[i].hidden || (only && (!after[i].byRule ||
							after[i].group != only->group || after[i].rule != only->rule)))
						continue;
					kind.lost++;
					kind.names.push_back(probes[i].name);
					losses.prized = losses.prized || prized == 1;

					Toll& toll = tolls[after[i].byRule ?
						std::make_pair((int)after[i].group, (int)after[i].rule) :
						std::make_pair(-1, -1)];
					toll.first += prized;
					toll.second++;
				}
			}

			Toll most(0, 0);
			for (const std::pair<const std::pair<int, int>, Toll>& each : tolls) {
				if (each.second <= most)
					continue;
				most = each.second;
				const bool byRule = each.first.first >= 0;
				losses.by = Judged(true, byRule, byRule ? each.first.first : 0,
					byRule ? each.first.second : 0);
			}
			losses.byOthers = tolls.size() > 1;
			return losses;
		}
	}

	std::vector<Probe> Probes(const std::map<std::string, ItemAttributes*>& bases,
			const std::vector<Catalogue::Source>& uniques,
			const std::vector<Catalogue::Source>& sets) {
		Maker maker(bases);

		// What the presets rank, by code and quality, and those ranked only while they
		// are ethereal, each of which is an item of its own. The bases among them are
		// of interest for what they rolled, which no plain item here has.
		std::set<CodeAndQuality> ranked;
		std::vector<const ItemForge::TestItem*> ethereal;
		for (const TestItems::Group& group : TestItems::Presets()) {
			for (const ItemForge::TestItem& preset : group.items) {
				const ConditionRows::Rows rows = ConditionRows::Read(preset.item);
				if (rows.ethereal == ConditionRows::IsEthereal)
					ethereal.push_back(&preset);
				else if (rows.quality != ConditionRows::NonMagic)
					ranked.insert({ rows.items, rows.quality });
			}
		}

		// The runes from Zod down, which is what their codes come to backwards.
		for (std::map<std::string, ItemAttributes*>::const_reverse_iterator base = bases.rbegin();
				base != bases.rend(); ++base)
			AddPlain(maker, base->first, *base->second, ranked);

		// The uniques from those that need the highest level to drop.
		std::vector<const Catalogue::Source*> byLevel;
		for (const Catalogue::Source& unique : uniques)
			byLevel.push_back(&unique);
		std::stable_sort(byLevel.begin(), byLevel.end(),
			[](const Catalogue::Source* a, const Catalogue::Source* b) { return a->level > b->level; });
		for (const Catalogue::Source* unique : byLevel) {
			const ItemAttributes* base = maker.Base(unique->baseCode);
			if (!base)
				continue;
			const bool high = IsHighClass(*base);
			maker.Add(high ? HighUniques : Uniques,
				high || ranked.count({ unique->baseCode, ConditionRows::Unique }) > 0,
				UniqueItem(unique->baseCode, unique->level), unique->name);
		}
		for (const Catalogue::Source& piece : sets)
			maker.Add(SetItems, ranked.count({ piece.baseCode, ConditionRows::Set }) > 0,
				piece.baseCode + " SET !ID", piece.name);
		for (const ItemForge::TestItem* preset : ethereal) {
			const ConditionRows::Rows rows = ConditionRows::Read(preset->item);
			const ItemAttributes* base = maker.Base(rows.items);
			if (base)
				maker.Add(rows.quality == ConditionRows::Set ? SetItems :
					IsHighClass(*base) ? HighUniques : Uniques, true, preset->item, preset->name);
		}
		return std::move(maker.probes);
	}

	unsigned int Losses::Lost() const {
		unsigned int lost = 0;
		for (const OfKind& kind : kinds)
			lost += kind.lost;
		return lost;
	}

	bool Losses::WorthAsking() const {
		if (prized)
			return true;
		const auto most = [](unsigned int lost, unsigned int shown) {
			return lost > 0 && lost * 4 >= shown * 3;
		};
		unsigned int shown = 0;
		for (const OfKind& kind : kinds)
			shown += kind.shown;
		return Lost() * 2 > shown ||
			most(kinds[HighUniques].lost + kinds[Uniques].lost,
				kinds[HighUniques].shown + kinds[Uniques].shown) ||
			most(kinds[SetItems].lost, kinds[SetItems].shown);
	}

	Losses Weigh(const std::vector<Probe>& probes, const std::vector<Judged>& before,
			const std::vector<Judged>& after) {
		return WeighThose(probes, before, after, NULL);
	}

	Losses WeighRule(const std::vector<Probe>& probes, const std::vector<Judged>& before,
			const std::vector<Judged>& after, unsigned int group, unsigned int rule) {
		const Judged only(true, true, group, rule);
		return WeighThose(probes, before, after, &only);
	}

	std::vector<std::string> Lines(const Losses& losses) {
		std::vector<std::string> lines;
		for (unsigned int kind = 0; kind < KindCount; kind++) {
			const Losses::OfKind& of = losses.kinds[kind];
			if (of.lost == 0)
				continue;
			std::string line = InARow(HowMany(losses, kind));
			line[0] = (char)toupper((unsigned char)line[0]);
			if (kind != Others && kind != Jewelry)
				line += (of.lost > Named ? ", including " : ": ") +
					InARow(std::vector<std::string>(of.names.begin(),
						of.names.begin() + (std::min)(of.names.size(), Named)));
			lines.push_back(line);
		}
		return lines;
	}

	std::string Summary(const Losses& losses) {
		std::vector<std::string> said;
		for (unsigned int kind = 0; kind < KindCount; kind++)
			if (losses.kinds[kind].lost > 0)
				for (const std::string& each : HowMany(losses, kind))
					said.push_back(each);
		return InARow(said);
	}
}
