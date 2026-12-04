#pragma once
#include "Motion.h"

namespace Drawing {
	// Whether a part of a panel is folded away, and how much of it there is room
	// for as it opens and shuts. Held by the panel rather than by what it draws
	// the part with, so that parts shown in turn can share one: what is folded
	// for one marker is folded for the next.
	class Fold {
		private:
			bool folded;
			bool turned;	// since the room was last asked for
			Tween room;

		public:
			Fold() : folded(false), turned(false) {};

			bool IsFolded() const { return folded; };
			void SetFolded(bool fold) {
				if (fold == folded)
					return;
				folded = fold;
				turned = true;
			};
			void Toggle() { SetFolded(!folded); };

			// How much of a height is shown now. Only a turn of the fold slides: a
			// part that comes to be taller while it is open is there at once.
			int Room(int full) {
				const int target = folded ? 0 : full;
				if (!turned)
					return room.Follow(target);
				turned = false;
				return room.Toward(target);
			};
	};
};