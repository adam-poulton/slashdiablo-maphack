#pragma once
#include "../Molecules/Sliderhook/SliderRange.h"

namespace Drawing {
	// How much of a colour is drawn over what is behind it, in whole percent. A
	// colour keeps its opacity beside it rather than in it, so a colour is still
	// a palette index wherever it is compared or checked.
	//
	// What can be drawn see-through follows from the game's two primitives, as
	// D2Glide draws them (ADR 0018):
	// - D2GFX_DrawLine's last argument is an alpha. 0xFF draws the line opaque,
	//   and anything below it blends it by that much.
	// - D2GFX_DrawRectangle has three see-through modes, 0, 1 and 2, drawn at an
	//   alpha of 0x40, 0x80 and 0xC0. BoxTrans names them by how much shows
	//   through: BTThreeFourths is the one a quarter opaque.
	namespace Opacity {
		const unsigned int Full = 100;

		// How finely an opacity can be chosen, which is what the colour is drawn
		// as: smoothly for a line, in the rectangle's quarters for a box.
		enum Steps { Smooth, Quarters };

		inline SliderRange Range(Steps steps) {
			return steps == Quarters ? SliderRange(25, Full, 25) : SliderRange(10, Full, 5);
		}

		// An opacity from a config file, which anybody can edit, put on a value
		// the colour can be drawn at.
		inline unsigned int Snap(unsigned int percent, Steps steps) {
			return Range(steps).Snap(percent);
		}

		// D2GFX_DrawLine's last argument. Opaque is the -1 BH has always passed,
		// so a line at full opacity is drawn by the same call as ever.
		inline unsigned int LineAlpha(unsigned int percent) {
			if (percent >= Full)
				return 0xFFFFFFFF;
			unsigned int alpha = (percent * 0xFF + Full / 2) / Full;
			return alpha < 0xFF ? alpha : 0xFE;
		}

		// D2GFX_DrawRectangle's mode for the quarter nearest the opacity. A box at
		// full opacity keeps the mode it is drawn in, as the game has more than one
		// that is opaque.
		inline unsigned int BoxMode(unsigned int percent, unsigned int opaqueMode) {
			switch (Snap(percent, Quarters)) {
				case 25: return 0;
				case 50: return 1;
				case 75: return 2;
				default: return opaqueMode;
			}
		}
	}
}
