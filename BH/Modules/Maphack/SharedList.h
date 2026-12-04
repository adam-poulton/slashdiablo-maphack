#pragma once
#include <mutex>
#include <string>
#include <utility>
#include <vector>

// A list of marks, held for the map that draws by them and the window that edits
// them, which need not be on one thread: each takes a copy and gives a whole list
// back.
//
// An Entry has a Normalize() that puts it in the one form it is kept in, and
// compares equal to another that does the same thing. ToJson() and FromJson()
// beside it write a list of them as text and read it back.
template <class Entry>
class SharedList {
	private:
		mutable std::mutex guard;
		std::vector<Entry> entries;
		std::string json;		// the entries as ToJson() writes them, kept in step
		unsigned int revision;
	public:
		explicit SharedList(const std::vector<Entry>& first = std::vector<Entry>()) :
			entries(first), json(ToJson(first)), revision(0) {};

		std::vector<Entry> Get() const {
			std::lock_guard<std::mutex> lock(guard);
			return entries;
		};

		// Takes the entries, each put in its one form. Nothing changes where they
		// are the ones already held.
		void Set(std::vector<Entry> given) {
			for (Entry& entry : given)
				entry.Normalize();
			std::string text = ToJson(given);
			std::lock_guard<std::mutex> lock(guard);
			if (given == entries)
				return;
			entries.swap(given);
			json.swap(text);
			revision++;
		};

		// The entries as JSON text, which costs a copy and no more: it is asked
		// every frame by whatever watches for a change.
		std::string Json() const {
			std::lock_guard<std::mutex> lock(guard);
			return json;
		};

		// Takes the entries FromJson() reads, and answers whether it could.
		bool SetJson(const std::string& text) {
			std::vector<Entry> read;
			if (!FromJson(text, read))
				return false;
			Set(read);
			return true;
		};

		// Moves on each time the entries change, so a copy can be told from what is
		// held without comparing the two.
		unsigned int Revision() const {
			std::lock_guard<std::mutex> lock(guard);
			return revision;
		};
};
