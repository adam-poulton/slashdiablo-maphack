#pragma once
#include <functional>
#include <mutex>
#include <string>
#include "ItemForge.h"

namespace ItemForge {
	// The filter, held for the game that judges items by it, the window that
	// edits it and the file it is kept in, which need not be on one thread: each
	// takes a copy and gives a whole filter back.
	//
	// It is held twice. The window edits the filter as it is now, which is
	// written to the file only when the player saves it. The game judges items
	// by the filter in force: each list as it was read or last saved, so that
	// an edit reaches the ground once it is saved, and a filter of thousands of
	// rules is not made ready again for every key pressed while editing it.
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

			// The filter as it is now.
			Filter Get() const;

			// Nothing changes where this is the filter already held.
			void Set(const Filter& filter);

			// Changes one thing in place, as Set() of the whole filter with it
			// changed would, without the filter being copied: it can hold thousands
			// of rules, and one thing in it changes with every key pressed while it
			// is edited. list is the one the thing is in.
			//
			// change is handed a filter in its one form and leaves it in that form,
			// and is called more than once, each time with another copy of it. seen
			// is the Revision() the caller's own copy was taken at, and is brought
			// up to what it is now. False, with change never called, where the
			// filter has changed since then.
			bool Change(List list, const std::function<void(Filter&)>& change,
				unsigned int& seen);

			// Moves on each time the filter changes, so a copy can be told from
			// what is held without comparing the two.
			unsigned int Revision() const;

			// The same for what items are judged by, which is all of the filter
			// but the items it is tried on, and whether that differs from the
			// filter in force.
			unsigned int RulesRevision() const;
			bool RulesChanged() const;

			// The filter in force, and what moves on each time it changes.
			Filter InForce() const;
			unsigned int InForceRevision() const;

			// Whether a list differs from what it was read or last kept as, and
			// taking it as it is now as that, which puts it in force. Cheap enough
			// to ask every frame: what changed is worked out as the filter does.
			bool Changed(List list) const;
			bool HasChanges() const;
			void Keep(List list);

			// One list as the file keeps it, a JSON array, written only when it is
			// asked for, which is when it is saved. Given no text, or text that is
			// not a list, the list is put back as it starts.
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
			bool settled;			// the two are the same
			Filter kept;			// each list as it was read or last kept
			Filter inForce;			// those lists, in the one form
			Filter defaults;
			bool changed[ListCount];
			unsigned int revision;
			unsigned int rulesRevision;
			unsigned int inForceRevision;

			// Brings what is held up to date with what was given, and what is
			// said of each list's having changed. Both assume the lock is held.
			void Settle();
			void JudgeChanges();
	};
}
