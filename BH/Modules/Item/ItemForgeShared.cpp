#include "ItemForgeShared.h"
#include "ItemForgeCodec.h"

namespace ItemForge {
	namespace {
		const char* const ListKeys[Shared::ListCount] = { "tiers", "nameParts", "groups",
			"testItems" };

		std::string ListText(const Filter& filter, Shared::List list) {
			switch (list) {
			case Shared::Tiers: return TiersToJson(filter.tiers);
			case Shared::NameParts: return NamePartsToJson(filter.nameParts);
			case Shared::TestItems: return TestItemsToJson(filter.testItems);
			default: return GroupsToJson(filter.groups);
			}
		}

		bool SameList(const Filter& one, const Filter& other, Shared::List list) {
			switch (list) {
			case Shared::Tiers: return one.tiers == other.tiers;
			case Shared::NameParts: return one.nameParts == other.nameParts;
			case Shared::TestItems: return one.testItems == other.testItems;
			default: return one.groups == other.groups;
			}
		}

		void CopyList(const Filter& from, Filter& to, Shared::List list) {
			switch (list) {
			case Shared::Tiers: to.tiers = from.tiers; break;
			case Shared::NameParts: to.nameParts = from.nameParts; break;
			case Shared::TestItems: to.testItems = from.testItems; break;
			default: to.groups = from.groups; break;
			}
		}

		// Reads one list into the filter, or puts it back as it starts.
		void ReadList(Filter& filter, Shared::List list, const std::string* text) {
			Filter fresh = Defaults();
			switch (list) {
			case Shared::Tiers:
				if (!text || !TiersFromJson(*text, filter.tiers))
					filter.tiers = fresh.tiers;
				break;
			case Shared::NameParts:
				if (!text || !NamePartsFromJson(*text, filter.nameParts))
					filter.nameParts = fresh.nameParts;
				break;
			case Shared::TestItems:
				if (!text || !TestItemsFromJson(*text, filter.testItems))
					filter.testItems = fresh.testItems;
				break;
			default:
				if (!text || !GroupsFromJson(*text, filter.groups))
					filter.groups = fresh.groups;
				break;
			}
		}
	}

	Shared::Shared() : given(Defaults()), settled(true), revision(1), rulesRevision(1),
			inForceRevision(1) {
		held = given;
		Normalize(held);
		kept = held;
		inForce = held;
		defaults = held;
		JudgeChanges();
	}

	void Shared::Settle() {
		Filter now = given;
		Normalize(now);
		settled = now == given;
		if (now == held)
			return;
		if (now.tiers != held.tiers || now.nameParts != held.nameParts ||
				now.groups != held.groups)
			rulesRevision++;
		held = std::move(now);
		revision++;
		JudgeChanges();
	}

	void Shared::JudgeChanges() {
		for (int list = 0; list < ListCount; list++)
			changed[list] = !SameList(held, kept, (List)list);
	}

	Filter Shared::Get() const {
		std::lock_guard<std::mutex> lock(guard);
		return held;
	}

	void Shared::Set(const Filter& filter) {
		std::lock_guard<std::mutex> lock(guard);
		given = filter;
		Settle();
	}

	bool Shared::Change(List list, const std::function<void(Filter&)>& change,
			unsigned int& seen) {
		std::lock_guard<std::mutex> lock(guard);
		if (seen != revision)
			return false;
		if (!settled) {
			given = held;
			settled = true;
		}
		change(given);
		change(held);
		if (list != TestItems)
			rulesRevision++;
		seen = ++revision;
		JudgeChanges();
		return true;
	}

	unsigned int Shared::Revision() const {
		std::lock_guard<std::mutex> lock(guard);
		return revision;
	}

	unsigned int Shared::RulesRevision() const {
		std::lock_guard<std::mutex> lock(guard);
		return rulesRevision;
	}

	bool Shared::RulesChanged() const {
		std::lock_guard<std::mutex> lock(guard);
		return changed[Tiers] || changed[NameParts] || changed[Groups];
	}

	Filter Shared::InForce() const {
		std::lock_guard<std::mutex> lock(guard);
		return inForce;
	}

	unsigned int Shared::InForceRevision() const {
		std::lock_guard<std::mutex> lock(guard);
		return inForceRevision;
	}

	bool Shared::Changed(List list) const {
		std::lock_guard<std::mutex> lock(guard);
		return changed[list];
	}

	bool Shared::HasChanges() const {
		std::lock_guard<std::mutex> lock(guard);
		for (int list = 0; list < ListCount; list++)
			if (changed[list])
				return true;
		return false;
	}

	void Shared::Keep(List list) {
		std::lock_guard<std::mutex> lock(guard);
		CopyList(held, kept, list);
		Filter now = kept;
		Normalize(now);
		if (now != inForce) {
			inForce = now;
			inForceRevision++;
		}
		JudgeChanges();
	}

	std::string Shared::ListJson(List list) const {
		std::lock_guard<std::mutex> lock(guard);
		return ListText(held, list);
	}

	void Shared::SetListJson(List list, const std::string* text) {
		std::lock_guard<std::mutex> lock(guard);
		ReadList(given, list, text);
		Settle();
	}

	bool Shared::IsDefault(List list) const {
		std::lock_guard<std::mutex> lock(guard);
		return SameList(held, defaults, list);
	}

	const char* Shared::ListKey(List list) {
		return ListKeys[list];
	}
}
