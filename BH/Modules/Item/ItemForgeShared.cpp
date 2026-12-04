#include "ItemForgeShared.h"
#include "ItemForgeCodec.h"
#include "../Forge/ForgeCodec.h"

typedef ForgeCodec::Json JsonValue;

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

	Shared::Shared() : given(Defaults()), revision(0) {
		Filter fresh = Defaults();
		for (int list = 0; list < ListCount; list++)
			defaults[list] = ListText(fresh, (List)list);
		Settle();
	}

	void Shared::Settle() {
		Filter settled = given;
		Normalize(settled);
		if (settled == held && !whole.empty())
			return;
		held = settled;
		whole = "{";
		for (int list = 0; list < ListCount; list++) {
			lists[list] = ListText(held, (List)list);
			whole += std::string(list ? "," : "") + "\"" + ListKeys[list] + "\":" + lists[list];
		}
		whole += "}";
		revision++;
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

	unsigned int Shared::Revision() const {
		std::lock_guard<std::mutex> lock(guard);
		return revision;
	}

	std::string Shared::Json() const {
		std::lock_guard<std::mutex> lock(guard);
		return whole;
	}

	bool Shared::SetJson(const std::string& text) {
		JsonValue parsed = JsonValue::parse(text, NULL, false);
		if (!parsed.is_object())
			return false;

		Filter read;
		for (int list = 0; list < ListCount; list++) {
			JsonValue::const_iterator member = parsed.find(ListKeys[list]);
			if (member == parsed.end()) {
				ReadList(read, (List)list, NULL);
				continue;
			}
			std::string listText = member->dump(-1, ' ', false, JsonValue::error_handler_t::replace);
			ReadList(read, (List)list, &listText);
		}

		std::lock_guard<std::mutex> lock(guard);
		given = read;
		Settle();
		return true;
	}

	std::string Shared::ListJson(List list) const {
		std::lock_guard<std::mutex> lock(guard);
		return lists[list];
	}

	void Shared::SetListJson(List list, const std::string* text) {
		std::lock_guard<std::mutex> lock(guard);
		ReadList(given, list, text);
		Settle();
	}

	bool Shared::IsDefault(List list) const {
		std::lock_guard<std::mutex> lock(guard);
		return lists[list] == defaults[list];
	}

	const char* Shared::ListKey(List list) {
		return ListKeys[list];
	}
}
