#include "ItemForgeImport.h"
#include <cctype>
#include <cstring>
#include <sstream>
#include <vector>
#include "ItemFilter.h"
#include "ItemForgeMatch.h"

namespace ItemForge {
	namespace {
		const char* const LineStart = "ItemDisplay[";
		const char* const NameToken = "%NAME%";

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

		bool HasMapColor(const Action& action) {
			return IsColor(action.borderColor) || IsColor(action.colorOnMap) ||
				IsColor(action.dotColor) || IsColor(action.pxColor) || IsColor(action.lineColor);
		}

		// A line that carries on, as what it does to the name.
		void ReadNameChange(const std::string& text, NamePart& part) {
			const std::string token = NameToken;
			size_t at = text.find(token);
			if (at == std::string::npos) {
				part.change = Replace;
				part.text = text;
				return;
			}

			std::string before = text.substr(0, at);
			std::string after = text.substr(at + token.length());
			if ((!before.empty() && !after.empty()) || after.find(token) != std::string::npos) {
				part.change = Around;
				part.text = text;
				return;
			}

			// A colour and nothing else ahead of the name is the name's colour.
			if (after.empty() && before.length() > 2 && before[0] == '%' &&
					before[before.length() - 1] == '%') {
				std::string color = before.substr(1, before.length() - 2);
				const std::vector<std::string>& colors = ColorNames();
				for (const std::string& known : colors) {
					if (known == color) {
						part.change = Colour;
						part.text = color;
						return;
					}
				}
			}
			part.change = after.empty() ? Prefix : Suffix;
			part.text = after.empty() ? before : after;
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
			return Fail(error, "Not an ItemDisplay line: it has to start with ItemDisplay[");
		// Looked for past where a comment starts as well: pasted into one line, the
		// lines after a commented one are in its comment.
		if (text.find(start, start.length()) != std::string::npos)
			return Fail(error, "More than one ItemDisplay line: paste them one at a time");
		size_t closes = text.find("]:");
		if (closes == std::string::npos)
			return Fail(error, "Not an ItemDisplay line: its condition has to end with ]:");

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

		const bool onlyDescribes = described && !named && !HasMapColor(action);
		if (!action.stopProcessing || onlyDescribes) {
			if (HasMapColor(action))
				return Fail(error, "A line that carries on cannot mark the map: "
					"take %CONTINUE% out and make it a rule");
			NamePart part;
			part.enabled = false;
			part.condition = condition;
			// The older filter's name walk passes over a line that names nothing.
			if (!named) {
				part.change = Prefix;
				part.text.clear();
			} else {
				ReadNameChange(label, part);
			}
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
		look.marker = MarkerFor({ &action }, PING_LEVEL_ALL);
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

	namespace {
		const char* const AliasStart = "ConditionGroup[";
		const char* const RegionStart = "#region";
		const char* const RegionEnd = "#endregion";

		bool StartsWith(const std::string& text, const char* start) {
			return text.compare(0, strlen(start), start) == 0;
		}

		bool HasWord(const std::string& text) {
			for (char c : text)
				if (isalnum((unsigned char)c))
					return true;
			return false;
		}

		// What follows the slashes of a comment line.
		std::string CommentBody(const std::string& line) {
			size_t body = line.find_first_not_of('/');
			return body == std::string::npos ? std::string() : Trimmed(line.substr(body));
		}

		// A heading's name, without the dash or colon "#region - Runes" puts before it.
		std::string HeadingName(const std::string& body) {
			std::string name = Trimmed(body.substr(strlen(RegionStart)));
			if (!name.empty() && (name[0] == '-' || name[0] == ':'))
				name = Trimmed(name.substr(1));
			return name;
		}

		// A line as the older filter reads it: everything from the first // on is
		// a comment, and the key is what comes before the first colon.
		void SplitLine(const std::string& line, std::string& read, std::string& comment) {
			size_t at = line.find("//");
			read = Trimmed(at == std::string::npos ? line : line.substr(0, at));
			comment = at == std::string::npos ? std::string() : CommentBody(line.substr(at));
		}

		std::string Key(const std::string& read) {
			return Trimmed(read.substr(0, read.find(':')));
		}

		// The parts of a rule that say what it does to an item.
		Rule Effect(const Filter& filter, Rule rule) {
			Filter one;
			one.tiers = filter.tiers;
			rule.name.clear();
			rule.enabled = true;
			rule.locked = false;
			Group group;
			group.rules.push_back(rule);
			one.groups.push_back(group);
			Normalize(one);
			return one.groups[0].rules[0];
		}

		NamePart Effect(NamePart part) {
			Filter one;
			part.name.clear();
			part.enabled = true;
			one.nameParts.push_back(part);
			Normalize(one);
			return one.nameParts[0];
		}

		// What a filter, and the lines read before the one in hand, already do,
		// by condition.
		class Known {
			public:
				Known(const Filter& filter) : filter(filter) {
					for (const Group& group : filter.groups)
						for (const Rule& rule : group.rules)
							rules[Trimmed(rule.condition)].push_back({ Effect(filter, rule), 0 });
					for (const NamePart& part : filter.nameParts)
						parts[Trimmed(part.condition)].push_back({ Effect(part), 0 });
				}

				// The line before that does the same, 0 for the filter, and -1 for
				// none. A line kept is known from then on.
				int Before(const Imported& imported, unsigned int line, bool keep) {
					if (imported.kind == Imported::IsRule)
						return Find(rules, Effect(filter, imported.rule), line, keep);
					return Find(parts, Effect(imported.part), line, keep);
				}

			private:
				template <class T>
				struct Seen {
					T effect;
					unsigned int line;
				};

				template <class T>
				static int Find(std::map<std::string, std::vector<Seen<T>>>& seen, const T& effect,
						unsigned int line, bool keep) {
					std::vector<Seen<T>>& same = seen[Trimmed(effect.condition)];
					for (const Seen<T>& one : same)
						if (one.effect == effect)
							return (int)one.line;
					if (keep)
						same.push_back({ effect, line });
					return -1;
				}

				const Filter& filter;
				std::map<std::string, std::vector<Seen<Rule>>> rules;
				std::map<std::string, std::vector<Seen<NamePart>>> parts;
		};

		// The reason a condition cannot be read, for each entry not refused yet,
		// all read at once.
		void RefuseUnreadable(std::vector<ImportEntry>& entries, const ItemFilterSettings& settings) {
			Filter all;
			all.groups.push_back(Group());
			std::vector<size_t> ruleAt, partAt;
			for (size_t i = 0; i < entries.size(); i++) {
				if (entries[i].status == ImportEntry::Refused)
					continue;
				const Imported& imported = entries[i].imported;
				if (imported.kind == Imported::IsRule) {
					Rule rule;
					rule.condition = imported.rule.condition;
					all.groups[0].rules.push_back(rule);
					ruleAt.push_back(i);
				} else {
					NamePart part;
					part.condition = imported.part.condition;
					all.nameParts.push_back(part);
					partAt.push_back(i);
				}
			}

			Compiled compiled(all, settings);
			for (const Problem& problem : compiled.Problems()) {
				ImportEntry& entry = entries[problem.where == Problem::InRule ?
					ruleAt[problem.index] : partAt[problem.index]];
				if (entry.status == ImportEntry::Refused)
					continue;
				entry.status = ImportEntry::Refused;
				entry.reason = "Its condition cannot be read. " + problem.message;
			}
		}
	}

	std::vector<ImportEntry> ReadImport(const std::string& text, const Filter& filter,
			const std::map<std::string, std::string>& aliases, const ItemFilterSettings& settings) {
		std::vector<std::string> lines;
		std::stringstream reader(text);
		std::string line;
		while (std::getline(reader, line))
			lines.push_back(Trimmed(line));

		// The text's aliases, wherever they are in it: the older filter reads
		// them all before any rule. The first of two with one name is the one
		// read.
		std::map<std::string, std::string> inEffect = aliases;
		std::map<std::string, bool> own;
		for (const std::string& written : lines) {
			std::string read, comment;
			SplitLine(written, read, comment);
			std::string key = Key(read);
			if (!StartsWith(key, AliasStart) || key.length() < strlen(AliasStart) + 1 ||
					key[key.length() - 1] != ']')
				continue;
			std::string name = key.substr(strlen(AliasStart), key.length() - strlen(AliasStart) - 1);
			if (own[name])
				continue;
			own[name] = true;
			size_t colon = read.find(':');
			inEffect[name] = colon == std::string::npos ? std::string() : Trimmed(read.substr(colon + 1));
		}

		std::vector<ImportEntry> entries;
		std::vector<std::string> headings;
		std::string over;		// a comment line over the lines in hand
		for (size_t n = 0; n < lines.size(); n++) {
			const std::string& written = lines[n];
			if (written.empty()) {
				over.clear();
				continue;
			}

			std::string item = written;
			bool commentedOut = false;
			if (StartsWith(written, "//")) {
				std::string body = CommentBody(written);
				if (StartsWith(body, RegionEnd)) {
					if (!headings.empty())
						headings.pop_back();
					over.clear();
					continue;
				}
				if (StartsWith(body, RegionStart)) {
					headings.push_back(HeadingName(body));
					over.clear();
					continue;
				}
				if (!StartsWith(body, LineStart)) {
					if (HasWord(body))
						over = body;
					continue;
				}
				item = body;
				commentedOut = true;
			}

			std::string read, comment;
			SplitLine(item, read, comment);
			if (!StartsWith(Key(read), LineStart)) {
				over.clear();
				continue;
			}

			ImportEntry entry;
			entry.line = (unsigned int)n + 1;
			entry.text = written;
			entry.commentedOut = commentedOut;
			entry.heading = headings.empty() ? std::string() : headings.back();
			std::string error;
			if (ImportLine(read, filter, inEffect, entry.imported, &error)) {
				const std::string name = HasWord(comment) ? comment : over;
				entry.imported.rule.name = entry.imported.part.name = name;
			} else {
				entry.status = ImportEntry::Refused;
				entry.reason = error;
			}
			entries.push_back(entry);
		}

		RefuseUnreadable(entries, settings);

		Known known(filter);
		for (ImportEntry& entry : entries) {
			if (entry.status == ImportEntry::Refused)
				continue;
			// A line commented out is never read, so it is no reason to leave out
			// one after it.
			int before = known.Before(entry.imported, entry.line, !entry.commentedOut);
			if (before >= 0) {
				entry.status = ImportEntry::AlreadyIn;
				entry.reason = before == 0 ? "Already in the Forge" :
					"The same as line " + std::to_string(before);
			}
			entry.take = entry.status == ImportEntry::Ready && !entry.commentedOut;
		}
		return entries;
	}

	ImportAdded AddImport(Filter& filter, const std::vector<ImportEntry>& entries, int into,
			const std::string& unheaded, bool enabled) {
		bool headed = into < 0 || into >= (int)filter.groups.size();
		for (const ImportEntry& entry : entries)
			if (entry.take && !entry.heading.empty())
				headed = true;

		ImportAdded added;
		bool runOpen = false;
		std::string runHeading;
		for (const ImportEntry& entry : entries) {
			if (!entry.take || entry.status == ImportEntry::Refused)
				continue;
			const bool on = enabled && !entry.commentedOut;
			if (entry.imported.kind == Imported::IsNamePart) {
				NamePart part = entry.imported.part;
				part.enabled = on;
				filter.nameParts.push_back(part);
				added.nameParts++;
				continue;
			}

			int group = into;
			if (headed) {
				if (!runOpen || entry.heading != runHeading) {
					Group made;
					made.name = entry.heading.empty() ? unheaded : entry.heading;
					filter.groups.push_back(made);
					added.newGroups++;
					runOpen = true;
					runHeading = entry.heading;
				}
				group = (int)filter.groups.size() - 1;
			}
			Rule rule = entry.imported.rule;
			rule.enabled = on;
			filter.groups[group].rules.push_back(rule);
			if (added.firstGroup < 0)
				added.firstGroup = group;
			added.rules++;
		}
		return added;
	}
	namespace {
		// A count as it is read, with its thousands set apart.
		std::string Number(unsigned int count) {
			std::string digits = std::to_string(count), said;
			for (size_t i = 0; i < digits.size(); i++) {
				if (i > 0 && (digits.size() - i) % 3 == 0)
					said += ',';
				said += digits[i];
			}
			return said;
		}

		std::string Counted(unsigned int count, const char* one, const char* many) {
			return Number(count) + " " + (count == 1 ? one : many);
		}

		// "a", "a and b", "a, b and c".
		std::string Listed(const std::vector<std::string>& said) {
			std::string text;
			for (size_t i = 0; i < said.size(); i++) {
				if (i > 0)
					text += i + 1 == said.size() ? " and " : ", ";
				text += said[i];
			}
			return text;
		}
	}

	std::string DescribeImport(const std::vector<ImportEntry>& entries, const ImportAdded& added) {
		std::vector<std::string> adds;
		if (added.rules > 0) {
			std::string rules = Counted(added.rules, "rule", "rules");
			if (added.newGroups == 1)
				rules += " in a new group";
			else if (added.newGroups > 1)
				rules += " in " + Number(added.newGroups) + " new groups";
			adds.push_back(rules);
		}
		if (added.nameParts > 0)
			adds.push_back(Counted(added.nameParts, "name part", "name parts"));

		unsigned int already = 0, refused = 0, commented = 0, unticked = 0;
		for (const ImportEntry& entry : entries) {
			if (entry.take)
				continue;
			if (entry.status == ImportEntry::Refused)
				refused++;
			else if (entry.status == ImportEntry::AlreadyIn)
				already++;
			else if (entry.commentedOut)
				commented++;
			else
				unticked++;
		}
		std::vector<std::string> leaves;
		if (already > 0)
			leaves.push_back(Number(already) + " already in the Forge");
		if (refused > 0)
			leaves.push_back(Number(refused) + " with errors");
		if (commented > 0)
			leaves.push_back(Number(commented) + " commented out");
		if (unticked > 0)
			leaves.push_back(Number(unticked) + " unticked");

		std::string text = adds.empty() ? "Adds nothing." : "Adds " + Listed(adds) + ".";
		if (!leaves.empty())
			text += " Leaves out " + Listed(leaves) + ".";
		return text;
	}

	bool IsListed(const ImportEntry& entry, ImportShow show, bool commented) {
		if (entry.commentedOut && !commented)
			return false;
		switch (show) {
		case ShowNew: return entry.status == ImportEntry::Ready;
		case ShowAlreadyIn: return entry.status == ImportEntry::AlreadyIn;
		case ShowErrors: return entry.status == ImportEntry::Refused;
		default: return true;
		}
	}

	std::vector<std::string> ImportShowLabels(const std::vector<ImportEntry>& entries,
			bool commented) {
		static const char* const Labels[ImportShowCount] = { "All", "New", "Already in", "Errors" };
		std::vector<std::string> labels;
		for (int show = 0; show < ImportShowCount; show++) {
			unsigned int listed = 0;
			for (const ImportEntry& entry : entries)
				listed += IsListed(entry, (ImportShow)show, commented) ? 1 : 0;
			labels.push_back(std::string(Labels[show]) + " " + Number(listed));
		}
		return labels;
	}

	std::string ImportTitle(const ImportAdded& added) {
		std::vector<std::string> adds;
		if (added.rules > 0)
			adds.push_back(Counted(added.rules, "rule", "rules"));
		if (added.nameParts > 0)
			adds.push_back(Counted(added.nameParts, "name part", "name parts"));
		return adds.empty() ? "Import" : "Import " + Listed(adds);
	}

	std::string ImportBecomes(const ImportEntry& entry) {
		const Rule& rule = entry.imported.rule;
		std::string said = entry.imported.kind == Imported::IsNamePart ? "Name part" :
			rule.hide ? "Hiding rule" : rule.tier.empty() ? "Rule" : "Rule in " + rule.tier;
		return entry.commentedOut ? said + ", switched off" : said;
	}
}
