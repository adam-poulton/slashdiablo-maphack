#include "ItemForge.h"
#include <algorithm>
#include <sstream>
#include <unordered_map>
#include "ConditionTree.h"
#include "ItemFilter.h"

namespace ItemForge {
	namespace {
		const char* const NameToken = "%NAME%";

		std::string Trimmed(const std::string& text) {
			size_t start = text.find_first_not_of(" \t\r\n");
			if (start == std::string::npos)
				return std::string();
			size_t end = text.find_last_not_of(" \t\r\n");
			return text.substr(start, end - start + 1);
		}

		std::string Upper(std::string text) {
			std::transform(text.begin(), text.end(), text.begin(),
				[](unsigned char c) { return (char)toupper(c); });
			return text;
		}

		bool IsColorName(const std::string& name) {
			const std::vector<std::string>& names = ColorNames();
			return std::find(names.begin(), names.end(), name) != names.end();
		}

		bool TierNamed(const std::vector<Tier>& tiers, size_t before, const std::string& name) {
			for (size_t i = 0; i < before && i < tiers.size(); i++)
				if (tiers[i].name == name)
					return true;
			return false;
		}

		// The base layer of the filter BH ships with, which every rule below it
		// there wraps its own text around.
		struct SeedPart {
			const char* name;
			const char* condition;
			NameChange change;
			const char* text;
		};

		const SeedPart SeedParts[] = {
			{ "Rune", "RUNE>0", Colour, "ORANGE" },

			{ "Unique", "UNI", Colour, "GOLD" },
			{ "Set", "SET", Colour, "GREEN" },
			{ "Rare", "RARE", Colour, "YELLOW" },
			{ "Magic", "MAG", Colour, "BLUE" },
			{ "Runeword", "RW", Colour, "GRAY" },
			{ "Plain", "(NORM OR EXC OR ELT OR rin OR amu) NMAG !RW", Colour, "WHITE" },
			{ "Crafted", "CRAFT", Colour, "ORANGE" },

			{ "Sockets", "SOCK>0 !RW NMAG", Suffix, " %RED%(%SOCKETS%)" },
			{ "Ethereal", "ETH", Prefix, "%DARK_GREEN%Eth " },
			{ "Sells well in Normal", "!RW NMAG (NORM OR EXC OR ELT) PRICE>24999 DIFF=0",
				Suffix, " %GRAY%$" },
			{ "Sells well in Nightmare", "!RW NMAG (NORM OR EXC OR ELT) PRICE>29999 DIFF=1",
				Suffix, " %GRAY%$" },
			{ "Sells well in Hell", "!RW NMAG (NORM OR EXC OR ELT) PRICE>34999 DIFF=2",
				Suffix, " %GRAY%$" },

			// What follows the name in a label goes on in the item's own colour.
			{ "After a unique", "UNI", Suffix, "%GOLD%" },
			{ "After a set item", "SET", Suffix, "%GREEN%" },
			{ "After a rare", "RARE", Suffix, "%YELLOW%" },
			{ "After a magic item", "MAG", Suffix, "%BLUE%" },
			{ "After a runeword", "RW", Suffix, "%GOLD%" },
			{ "After a plain item", "(NORM OR EXC OR ELT OR rin OR amu) NMAG !RW",
				Suffix, "%WHITE%" },
			{ "After a crafted item", "CRAFT", Suffix, "%ORANGE%" },

			{ "Town portal scroll", "tsc", Replace, "%DARK_GREEN%+ %WHITE%TP" },
			{ "Identify scroll", "isc", Replace, "%DARK_GREEN%+ %WHITE%ID" },
			{ "Stamina potion", "vps", Replace, "%WHITE%+ Stamina" },
			{ "Antidote potion", "yps", Replace, "%DARK_GREEN%+ %WHITE%Anti" },
			{ "Thawing potion", "wms", Replace, "%YELLOW%+ %WHITE%Thaw" },
			{ "Rancid gas potion", "gps", Replace, "%DARK_GREEN%+ %WHITE%Rancid" },
			{ "Oil potion", "ops", Replace, "%ORANGE%+ %WHITE%Oil" },
			{ "Choking gas potion", "gpm", Replace, "%DARK_GREEN%+ %WHITE%Choke" },
			{ "Exploding potion", "opm", Replace, "%ORANGE%+ %WHITE%Explode" },
			{ "Strangling gas potion", "gpl", Replace, "%DARK_GREEN%+ %WHITE%Strangle" },
			{ "Fulminating potion", "opl", Replace, "%ORANGE%+ %WHITE%Fulminate" },
			{ "Minor healing potion", "hp1", Replace, "%RED%+ %WHITE%H1" },
			{ "Light healing potion", "hp2", Replace, "%RED%+ %WHITE%H2" },
			{ "Healing potion", "hp3", Replace, "%RED%+ %WHITE%H3" },
			{ "Greater healing potion", "hp4", Replace, "%RED%+ %WHITE%H4" },
			{ "Super healing potion", "hp5", Replace, "%RED%+ %WHITE%H5" },
			{ "Minor mana potion", "mp1", Replace, "%BLUE%+ %WHITE%M1" },
			{ "Light mana potion", "mp2", Replace, "%BLUE%+ %WHITE%M2" },
			{ "Mana potion", "mp3", Replace, "%BLUE%+ %WHITE%M3" },
			{ "Greater mana potion", "mp4", Replace, "%BLUE%+ %WHITE%M4" },
			{ "Super mana potion", "mp5", Replace, "%BLUE%+ %WHITE%M5" },
			{ "Key", "key", Replace, "%DARK_GREEN%+ %WHITE%KEY" },
			{ "Rejuvenation potion", "rvs", Replace, "%PURPLE%+ %PURPLE%R1" },
			{ "Full rejuvenation potion", "rvl", Replace, "%PURPLE%+ %PURPLE%R2 +" },
		};

		// A gem's type as GEMTYPE numbers it, and the colour its mark is in.
		struct SeedGem {
			const char* name;
			const char* color;
		};

		const SeedGem SeedGems[] = {
			{ "amethyst", "PURPLE" },
			{ "diamond", "WHITE" },
			{ "emerald", "DARK_GREEN" },
			{ "ruby", "RED" },
			{ "sapphire", "BLUE" },
			{ "topaz", "YELLOW" },
			{ "skull", "LIGHT_GRAY" },
		};

		struct SeedTier {
			const char* name;
			const char* color;			// the tag's, as a label names it
			unsigned int mapColor;		// the same colour on the automap
			bool line;
			unsigned int lineColor;
			int notify;
			unsigned int pingLevel;
		};

		// The two best are at level 0, as the shipped filter has them, so that no
		// ping setting can silence them.
		const SeedTier SeedTiers[] = {
			{ "T1", "ORANGE", 0x60, true, 0x68, 8, 0 },
			{ "T2", "PURPLE", 0x9B, true, 0x9B, 11, 0 },
			{ "T3", "RED", 0x0A, false, 0xFF, 1, 3 },
			{ "T4", "GOLD", 0x0D, false, 0xFF, NotifyDefault, 4 },
			{ "T5", "SAGE", 0x82, false, 0xFF, NotifyDefault, 5 },
			{ "T6", "GRAY", 0xD0, false, 0xFF, NotifyDefault, 6 },
		};

		// The 8 pixel box the older filter's %MAP% draws.
		const unsigned int SeedMarkerSize = 4;
	}

	Look::Look() : label(NameToken), notify(NotifyDefault), sound(0), pingLevel(0),
			noTracking(false) {
		marker.icon = MapIcon::None;
	}

	bool Look::operator==(const Look& other) const {
		return label == other.label && marker == other.marker && notify == other.notify &&
			sound == other.sound && pingLevel == other.pingLevel &&
			noTracking == other.noTracking;
	}

	void CopyParts(const Look& from, unsigned int parts, Look& onto) {
		if (parts & Label)
			onto.label = from.label;
		if (parts & Icon) {
			onto.marker.icon = from.marker.icon;
			onto.marker.size = from.marker.size;
			onto.marker.fillColor = from.marker.fillColor;
			onto.marker.fillOpacity = from.marker.fillOpacity;
			onto.marker.borderColor = from.marker.borderColor;
			onto.marker.borderOpacity = from.marker.borderOpacity;
			onto.marker.borderWidth = from.marker.borderWidth;
		}
		if (parts & Line) {
			onto.marker.line = from.marker.line;
			onto.marker.lineColor = from.marker.lineColor;
			onto.marker.lineOpacity = from.marker.lineOpacity;
		}
		if (parts & Notify)
			onto.notify = from.notify;
		if (parts & Sound)
			onto.sound = from.sound;
		if (parts & PingLevel)
			onto.pingLevel = from.pingLevel;
		if (parts & NoTracking)
			onto.noTracking = from.noTracking;
	}

	Rule::Rule() : enabled(true), hide(false), sets(AllParts), plainName(false),
		locked(false) {}

	bool Rule::operator==(const Rule& other) const {
		return name == other.name && enabled == other.enabled &&
			condition == other.condition && hide == other.hide && tier == other.tier &&
			sets == other.sets && look == other.look && description == other.description &&
			plainName == other.plainName && locked == other.locked;
	}

	void NormalizeLook(Look& look) {
		MapIconStyle& marker = look.marker;
		if (marker.icon >= MapIcon::IconCount)
			marker.icon = MapIcon::None;
		marker.size = (std::min)((std::max)(marker.size, MapIcon::MinSize), MapIcon::MaxSize);
		marker.borderWidth = (std::min)((std::max)(marker.borderWidth, MapIcon::MinBorder),
			MapIcon::MaxBorder);
		if (marker.fillColor > MapIcon::NoColor)
			marker.fillColor = MapIcon::NoColor;
		if (marker.borderColor > MapIcon::NoColor)
			marker.borderColor = MapIcon::NoColor;
		if (marker.lineColor >= MapIcon::PaletteSize)
			marker.lineColor = Look().marker.lineColor;
		marker.fillOpacity = Drawing::Opacity::Snap(marker.fillOpacity,
			MapIconStyle::IconOpacitySteps);
		marker.borderOpacity = Drawing::Opacity::Snap(marker.borderOpacity,
			MapIconStyle::IconOpacitySteps);
		marker.lineOpacity = Drawing::Opacity::Snap(marker.lineOpacity,
			MapIconStyle::LineOpacitySteps);

		bool isColor = look.notify >= 0 && look.notify < (int)NotifyColors;
		if (!isColor && look.notify != NotifyOff)
			look.notify = NotifyDefault;
		if (look.pingLevel > MaxPingLevel)
			look.pingLevel = MaxPingLevel;
	}

	void Normalize(Filter& filter) {
		for (size_t i = 0; i < filter.tiers.size(); i++) {
			Tier& tier = filter.tiers[i];
			tier.name = Trimmed(tier.name);
			NormalizeLook(tier.look);
			if (!tier.name.empty() && !TierNamed(filter.tiers, i, tier.name))
				continue;
			std::string base = tier.name.empty() ? "Tier" : tier.name;
			for (unsigned int number = tier.name.empty() ? (unsigned int)i + 1 : 2;; number++) {
				std::string candidate = base + " " + std::to_string(number);
				if (!TierNamed(filter.tiers, i, candidate)) {
					tier.name = candidate;
					break;
				}
			}
		}

		for (NamePart& part : filter.nameParts)
			Normalize(part);

		for (Group& group : filter.groups) {
			group.name = Trimmed(group.name);
			for (Rule& rule : group.rules)
				Normalize(filter, rule);
		}

		for (TestItem& test : filter.testItems)
			Normalize(test);
	}

	void Normalize(NamePart& part) {
		part.name = Trimmed(part.name);
		part.condition = Trimmed(part.condition);
		if (part.change >= NameChangeCount)
			part.change = Prefix;
		if (part.change == Colour)
			part.text = Upper(Trimmed(part.text));
	}

	void Normalize(const Filter& filter, Rule& rule) {
		rule.name = Trimmed(rule.name);
		rule.condition = Trimmed(rule.condition);
		rule.tier = Trimmed(rule.tier);
		if (rule.tier.empty() || !FindTier(filter, rule.tier)) {
			rule.tier.clear();
			rule.sets = AllParts;
		}
		rule.sets &= AllParts;

		// A part the rule takes from its tier is held as a new rule has it, so
		// two rules that show an item alike are alike.
		Look kept;
		CopyParts(rule.look, rule.sets, kept);
		NormalizeLook(kept);
		rule.look = kept;
	}

	void Normalize(TestItem& test) {
		test.name = Trimmed(test.name);
		test.item = Trimmed(test.item);
	}

	Filter Defaults() {
		Filter filter;

		for (const SeedTier& seed : SeedTiers) {
			Tier tier;
			tier.name = seed.name;
			tier.look.label = std::string("%") + seed.color + "%" + seed.name + " " + NameToken;
			tier.look.marker.icon = MapIcon::Square;
			tier.look.marker.size = SeedMarkerSize;
			tier.look.marker.fillColor = seed.mapColor;
			tier.look.marker.borderColor = MapIcon::NoColor;
			tier.look.marker.line = seed.line;
			tier.look.marker.lineColor = seed.lineColor;
			tier.look.notify = seed.notify;
			tier.look.pingLevel = seed.pingLevel;
			filter.tiers.push_back(tier);
		}

		// A gem is called by a mark in its colour and how good it is, the mark
		// larger for the two best.
		for (int high = 1; high >= 0; high--) {
			for (size_t type = 0; type < sizeof(SeedGems) / sizeof(SeedGems[0]); type++) {
				NamePart part;
				part.name = std::string(high ? "Fine " : "Lesser ") + SeedGems[type].name;
				part.condition = "GEMTYPE=" + std::to_string(type + 1) +
					(high ? " GEM>3" : " GEM<4");
				part.change = Replace;
				part.text = std::string("%") + SeedGems[type].color + "%" +
					(high ? "O" : "o") + " %WHITE%%GEMLEVEL%";
				filter.nameParts.push_back(part);
			}
		}

		for (const SeedPart& seed : SeedParts) {
			NamePart part;
			part.name = seed.name;
			part.condition = seed.condition;
			part.change = seed.change;
			part.text = seed.text;
			filter.nameParts.push_back(part);
		}

		Normalize(filter);
		return filter;
	}

	const Tier* FindTier(const Filter& filter, const std::string& name) {
		for (const Tier& tier : filter.tiers)
			if (tier.name == name)
				return &tier;
		return NULL;
	}

	unsigned int RulesUsing(const Filter& filter, const std::string& tier) {
		unsigned int count = 0;
		for (const Group& group : filter.groups)
			for (const Rule& rule : group.rules)
				if (!tier.empty() && rule.tier == tier)
					count++;
		return count;
	}

	bool RenameTier(Filter& filter, const std::string& given, const std::string& to) {
		// Copied: the name given may be the tier's own, which is about to change.
		const std::string from = given;
		std::string name = Trimmed(to);
		if (name.empty() || from.empty() || !FindTier(filter, from))
			return false;
		if (name == from)
			return true;
		if (FindTier(filter, name))
			return false;

		for (Tier& tier : filter.tiers)
			if (tier.name == from)
				tier.name = name;
		for (Group& group : filter.groups)
			for (Rule& rule : group.rules)
				if (rule.tier == from)
					rule.tier = name;
		return true;
	}

	bool RemoveTier(Filter& filter, const std::string& given) {
		// Copied: the name given may be the tier's own, which is about to go.
		const std::string name = given;
		if (name.empty() || !FindTier(filter, name))
			return false;

		for (Group& group : filter.groups) {
			for (Rule& rule : group.rules) {
				if (rule.tier != name)
					continue;
				rule.look = Resolve(filter, rule);
				rule.sets = AllParts;
				rule.tier.clear();
			}
		}
		filter.tiers.erase(std::remove_if(filter.tiers.begin(), filter.tiers.end(),
			[&name](const Tier& tier) { return tier.name == name; }), filter.tiers.end());
		return true;
	}

	Look Resolve(const Filter& filter, const Rule& rule) {
		const Tier* tier = rule.tier.empty() ? NULL : FindTier(filter, rule.tier);
		Look look = tier ? tier->look : Look();
		CopyParts(rule.look, tier ? rule.sets : (unsigned int)AllParts, look);
		return look;
	}

	const std::vector<std::string>& ColorNames() {
		static std::vector<std::string> names;
		if (names.empty()) {
			ActionReplace colors[] = { COLOR_REPLACEMENTS };
			for (const ActionReplace& color : colors)
				names.push_back(color.key);
		}
		return names;
	}

	std::string ApplyNamePart(const NamePart& part, const std::string& name) {
		switch (part.change) {
		case Colour:
			return IsColorName(part.text) ? "%" + part.text + "%" + name : name;
		case Prefix:
			return part.text + name;
		case Suffix:
			return name + part.text;
		case Around:
			return WrapLabel(part.text, name);
		case Replace:
			return part.text;
		default:
			return name;
		}
	}

	std::string CarryText(unsigned int from, unsigned int to, const std::string& text) {
		const std::string token = NameToken;
		if (from == to)
			return text;
		if (to == Colour)
			return std::string();
		if (from == Colour)
			return to == Around && IsColorName(text) ? "%" + text + "%" + token :
				to == Around ? token : std::string();

		const size_t first = text.find(token);
		if (to == Around) {
			if (first != std::string::npos)
				return text;
			return from == Suffix ? token + text : text + token;
		}
		if (from != Around || first == std::string::npos)
			return text;

		const size_t last = text.rfind(token);
		const std::string before = text.substr(0, first), after = text.substr(last + token.length());
		return to == Prefix ? before : to == Suffix ? after : before + after;
	}

	bool LosesName(const NamePart& part) {
		return part.change == Around && !part.text.empty() &&
			part.text.find(NameToken) == std::string::npos;
	}

	std::string WrapLabel(const std::string& label, const std::string& name) {
		if (label.empty())
			return name;
		const size_t tokenLength = std::string(NameToken).length();
		std::string wrapped;
		size_t at = 0;
		for (;;) {
			size_t found = label.find(NameToken, at);
			if (found == std::string::npos)
				break;
			wrapped.append(label, at, found - at);
			wrapped += name;
			at = found + tokenLength;
		}
		wrapped.append(label, at, std::string::npos);
		return wrapped;
	}

	namespace {
		// What reading a condition could not make sense of, kept to be said.
		class Unread : public ItemFilterDiagnostics {
			public:
				std::vector<std::string> tokens;

				void IgnoredToken(const std::string& token) override { tokens.push_back(token); }
				void UnreadableValue(const std::string& token) override { tokens.push_back(token); }
		};

		// One condition, read. Owns everything reading it made.
		class Reading {
			public:
				Reading() : rule(NULL), usable(true) {}

				~Reading() {
					delete rule;
					for (Condition* condition : raw)
						delete condition;
				}

				// Reads the text. False, with why in Problem(), where it is not a
				// condition the filter can judge by; it then matches nothing.
				bool Read(const std::string& text, ItemFilterSettings settings) {
					ConditionTree::Node tree;
					if (!ConditionTree::Parse(text, tree, &problem)) {
						usable = false;
						return false;
					}
					std::vector<std::string> leaves = ConditionTree::Leaves(tree);
					if (leaves.empty())
						return true;	// no condition: every item

					Unread unread;
					settings.diagnostics = &unread;
					// The filter keeps where it is up to in a line in a global, and
					// every line starts afresh.
					LastConditionType = CT_None;
					std::stringstream words(text);
					std::string word;
					while (words >> word)
						Condition::BuildConditions(raw, word, settings);

					size_t operands = 0;
					for (Condition* condition : raw)
						if (condition->conditionType == CT_Operand)
							operands++;

					if (!unread.tokens.empty()) {
						problem = "Not understood: ";
						for (size_t i = 0; i < unread.tokens.size(); i++)
							problem += (i ? ", " : "") + unread.tokens[i];
					} else if (operands != leaves.size()) {
						// Some of what the filter passes over it says nothing about.
						problem = "Part of the condition could not be read";
					}
					if (!problem.empty()) {
						usable = false;
						return false;
					}
					rule = new ::Rule(raw, NULL);
					bases = settings.bases;
					if (bases)
						could = rule->CouldMatch(*bases);
					return true;
				}

				bool Matches(const ItemFacts& facts, const FilterContext& context) {
					if (!usable)
						return false;
					return !rule || rule->Evaluate(facts, context);
				}

				// Whether an item of a base could match, so far as is known: only what
				// was read against the same bases is ruled out by one of them.
				bool CouldMatch(const std::shared_ptr<const ItemBases>& known,
						unsigned int base) const {
					return bases != known || could[base];
				}

				bool Usable() const { return usable; }
				const std::string& Why() const { return problem; }

			private:
				Reading(const Reading&);
				Reading& operator=(const Reading&);

				::Rule* rule;
				std::vector<Condition*> raw;
				std::shared_ptr<const ItemBases> bases;		// none before a condition is read
				ItemBases::Set could;
				bool usable;
				std::string problem;
		};

		typedef std::shared_ptr<Reading> ReadingPtr;
	}

	struct Readings::Impl {
		std::unordered_map<std::string, ReadingPtr> held;
	};

	Readings::Readings() : impl(new Impl()) {}

	Readings::~Readings() {}

	void Readings::Clear() {
		impl->held.clear();
	}

	size_t Readings::Size() const {
		return impl->held.size();
	}

	struct Compiled::Impl {
		Filter source;
		std::vector<Problem> problems;

		std::vector<std::vector<ReadingPtr>> rules;		// by group
		std::vector<std::vector<Look>> looks;			// by group, as Resolve() gives them
		std::vector<ReadingPtr> nameParts;

		// What an item is tried against, in the order it is tried: only what is
		// switched on and could be read.
		struct Place {
			unsigned int group, rule;
		};
		struct Tried {
			std::vector<Place> rules;
			std::vector<unsigned int> nameParts;
		};

		std::shared_ptr<const ItemBases> bases;
		Tried every;
		std::unordered_map<unsigned int, Tried> byBase;		// gathered so far

		// Those that could match an item of the same base, or all of them for one
		// of a base the tables do not have. ADR 0022 has why.
		const Tried& For(const ItemFacts& facts) {
			const unsigned int base = bases ? bases->Of(facts) : ItemBases::None;
			if (base == ItemBases::None)
				return every;
			std::unordered_map<unsigned int, Tried>::iterator found = byBase.find(base);
			if (found != byBase.end())
				return found->second;

			Tried& gathered = byBase[base];
			for (const Place& place : every.rules)
				if (rules[place.group][place.rule]->CouldMatch(bases, base))
					gathered.rules.push_back(place);
			for (unsigned int part : every.nameParts)
				if (nameParts[part]->CouldMatch(bases, base))
					gathered.nameParts.push_back(part);
			return gathered;
		}

		ReadingPtr Read(const std::string& text, const ItemFilterSettings& settings,
				Readings::Impl* readings, Problem::Where where, unsigned int group,
				unsigned int index) {
			ReadingPtr reading;
			if (readings) {
				std::unordered_map<std::string, ReadingPtr>::iterator held =
					readings->held.find(text);
				if (held != readings->held.end())
					reading = held->second;
			}
			if (!reading) {
				reading.reset(new Reading());
				reading->Read(text, settings);
				if (readings)
					readings->held[text] = reading;
			}
			if (!reading->Usable())
				problems.push_back({ where, group, index, reading->Why() });
			return reading;
		}
	};

	Compiled::Compiled(const Filter& filter, const ItemFilterSettings& settings,
			Readings* readings) : impl(new Impl()) {
		Readings::Impl* kept = readings ? readings->impl.get() : NULL;
		impl->source = filter;
		impl->bases = settings.bases;
		Normalize(impl->source);
		const Filter& source = impl->source;

		for (unsigned int g = 0; g < source.groups.size(); g++) {
			const Group& group = source.groups[g];
			impl->rules.push_back(std::vector<ReadingPtr>());
			impl->looks.push_back(std::vector<Look>());
			for (unsigned int r = 0; r < group.rules.size(); r++) {
				impl->rules[g].push_back(impl->Read(group.rules[r].condition, settings, kept,
					Problem::InRule, g, r));
				impl->looks[g].push_back(Resolve(source, group.rules[r]));
				if (group.enabled && group.rules[r].enabled && impl->rules[g][r]->Usable())
					impl->every.rules.push_back({ g, r });
			}
		}
		for (unsigned int p = 0; p < source.nameParts.size(); p++) {
			impl->nameParts.push_back(impl->Read(source.nameParts[p].condition, settings,
				kept, Problem::InNamePart, 0, p));
			if (source.nameParts[p].enabled && impl->nameParts[p]->Usable())
				impl->every.nameParts.push_back(p);
		}

		// Held by nothing but the readings, which is a reading no filter made
		// ready with them has any use for.
		if (kept) {
			for (std::unordered_map<std::string, ReadingPtr>::iterator it = kept->held.begin();
					it != kept->held.end();) {
				if (it->second.use_count() == 1)
					it = kept->held.erase(it);
				else
					++it;
			}
		}
	}

	Compiled::~Compiled() {}

	const Filter& Compiled::Source() const {
		return impl->source;
	}

	const std::vector<Problem>& Compiled::Problems() const {
		return impl->problems;
	}

	Verdict Compiled::Judge(const ItemFacts& facts, const FilterContext& context) {
		for (const Impl::Place& place : impl->For(facts).rules)
			if (impl->rules[place.group][place.rule]->Matches(facts, context))
				return ClaimedBy(place.group, place.rule, facts, context);
		return Verdict();
	}

	Verdict Compiled::ClaimedBy(unsigned int inGroup, unsigned int index, const ItemFacts& facts,
			const FilterContext& context) {
		const Filter& source = impl->source;
		const Rule& rule = source.groups[inGroup].rules[index];
		Verdict verdict;
		verdict.claimed = true;
		verdict.group = inGroup;
		verdict.rule = index;
		verdict.hide = rule.hide;
		verdict.look = impl->looks[inGroup][index];
		verdict.description = rule.description;

		std::string name = NameToken;
		if (!rule.plainName) {
			for (unsigned int p : impl->For(facts).nameParts) {
				if (!impl->nameParts[p]->Matches(facts, context))
					continue;
				const NamePart& part = source.nameParts[p];
				name = ApplyNamePart(part, name);
				verdict.nameParts.push_back(p);
				if (part.description.empty())
					continue;
				if (!verdict.description.empty())
					verdict.description += "%NL%";
				verdict.description += part.description;
			}
		}
		verdict.label = WrapLabel(verdict.look.label, name);
		return verdict;
	}
}
