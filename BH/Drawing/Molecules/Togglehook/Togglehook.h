#pragma once

#include "../../Hook.h"
#include "../../Motion/Motion.h"

namespace Drawing {
	// The switch, and the clear space between it and the word after it.
	#define TOGGLE_WIDTH		26
	#define TOGGLE_HEIGHT		12
	#define TOGGLE_LABEL_GAP	::Drawing::Tokens::Space::S

	// The word sits a little below the top of the switch, as a tick's label
	// does below the top of its box, so a switch and a tick line up on a row.
	#define TOGGLE_LABEL_TOP	2

	// A switch that is on or off, drawn as a tick box is: while on, a track
	// filled in the accent with a black knob at its right; while off, an empty
	// edged track with a grey knob at its left. The word after it says the same,
	// so the state is not carried by colour and position alone.
	//
	// For something that is switched on and off as a whole, where a tick would
	// read as one option among several.
	class Togglehook : public Hook {
		private:
			bool* state;
			Tween knob;		// how far along the track the knob is drawn

		public:
			Togglehook(HookGroup* group, unsigned int x, unsigned int y, bool* on);

			bool IsOn();
			void SetState(bool on);

			unsigned int GetXSize();
			unsigned int GetYSize() { return TOGGLE_HEIGHT; };
			unsigned int GetTextInset() { return TOGGLE_LABEL_TOP; };

			void OnDraw();
			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
			bool IsFocusable() { return true; };
	};
};
