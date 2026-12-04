#pragma once

#include "../../Hook.h"
#include "../../Opacity/Opacity.h"

namespace Drawing {
	class Linehook : public Hook {
		private:
			unsigned int color;//Color of the line hook 0-255.
			unsigned int x2, y2;//2 of the line hook.

		public:
			//Linehook Initaliztors, one for basic hooks and one for groups.
			Linehook(HookVisibility visiblity, unsigned int x, unsigned int y, unsigned int x2, unsigned int y2);
			Linehook(HookGroup* group, unsigned int x, unsigned int y, unsigned int x2, unsigned int y2);

			//Returns the color of the line hook.
			unsigned int GetColor();

			//Sets the color of the line hook.
			void SetColor(unsigned int newColor);


			//Get the size of the line hook.
			unsigned int GetX2();

			//Set the size of the x hook.
			void SetX2(unsigned int newX);

			//Filler to return nothing to base class.
			unsigned int GetXSize();
			unsigned int GetYSize();

			//Get the height of the line hook.
			unsigned int GetY2();

			//Set the height of the line hook.
			void SetY2(unsigned int newY);

			//Draw the text.
			void OnDraw();

			//Static line draw. The opacity is in percent (see Opacity.h).
			static bool Draw(unsigned int x, unsigned int y, unsigned int x2, unsigned int y2, unsigned int color,
				unsigned int opacity = Opacity::Full);

			// Whether the renderer draws a line at the opacity, and not opaque in
			// its place.
			static bool DrawsAt(unsigned int opacity);

			// Fills width by height pixels from x and y at any opacity, the same
			// pixels under every renderer: a line per row where only a line can
			// be drawn at the opacity, and otherwise a box.
			static void DrawRows(int x, int y, unsigned int width, unsigned int height, unsigned int color,
				unsigned int opacity);
	};
};