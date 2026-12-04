#pragma once
#include <mutex>
#include <string>
#include "ItemForge.h"

namespace ItemForge {
	// The filter, held for the game that judges items by it, the window that
	// edits it and the file it is kept in, which need not be on one thread: each
	// takes a copy and gives a whole filter back.
	//
	// It starts as Defaults(). What is taken out is always in the form
	// Normalize() gives.
	class Shared {
		public:
			// The lists the file keeps apart, each under a name of its own.
			enum List {
				Tiers,
				NameParts,
				Groups,
				TestItems,
				ListCount
			};

			Shared();

			Filter Get() const;

			// Nothing changes where this is the filter already held.
			void Set(const Filter& filter);

			// Moves on each time the filter changes, so a copy can be told from
			// what is held without comparing the two.
			unsigned int Revision() const;

			// The whole filter as the text of one JSON object, a member for each
			// list, and back. It costs a copy and no more, since it is asked every
			// frame by whatever watches for a change. Reading answers false for
			// text that is not an object, changing nothing; a list the object does
			// not hold, or holds as something else, is that list as it starts.
			std::string Json() const;
			bool SetJson(const std::string& text);

			// One list as the file keeps it, a JSON array. Given no text, or text
			// that is not a list, the list is put back as it starts.
			//
			// The lists can be given in any order: a rule's tier is looked for
			// among the tiers only once it is asked what the filter is.
			std::string ListJson(List list) const;
			void SetListJson(List list, const std::string* text);

			// Whether the list is as it starts, which is when the file has no need
			// to hold it.
			bool IsDefault(List list) const;

			// What the file calls the list.
			static const char* ListKey(List list);

		private:
			mutable std::mutex guard;
			Filter given;			// as it was handed in, a rule's tier not yet looked for
			Filter held;			// the same, in its one form
			std::string lists[ListCount];
			std::string defaults[ListCount];
			std::string whole;
			unsigned int revision;

			// Brings what is held and its text up to date with what was given.
			// Assumes the lock is held.
			void Settle();
	};
}
