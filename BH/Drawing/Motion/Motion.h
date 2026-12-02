#pragma once
#include <Windows.h>
#include "MotionCurve.h"

namespace Drawing {
	namespace Motion {
		// Whether anything slides into place at all. Off, a Tween is wherever
		// it was last asked to be, at once.
		bool IsOn();
		void SetOn(bool on);
	}

	// A position or a size that slides to wherever it is next wanted rather
	// than jumping there: a switch's knob, the mark under the tab in front.
	//
	// Whatever draws with it asks every frame where it is on its way to the
	// place it should be. The first place it is ever asked for it is at already,
	// so nothing slides in from nowhere as a window opens.
	//
	// Only where a thing is and how big it is move. A colour is one of the
	// palette's or it is not, so nothing fades.
	class Tween {
		private:
			int from, to;
			DWORD started;
			bool placed;

		public:
			Tween() : from(0), to(0), started(0), placed(false) {};

			int Toward(int target);

			// Keeps to a place that moves under it, as a tab's does while its
			// window is resized, rather than being seen to chase it: there at
			// once, or if it is still on its way somewhere, arriving at the new
			// place when it would have arrived at the old.
			int Follow(int target);

			// Puts it there at once, for a place it should not be seen to
			// travel to.
			void Jump(int target);
	};
};
