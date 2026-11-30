#pragma once
#include "../Hook.h"
#include "../Atoms/Icons/Icons.h"

namespace Drawing {
	// One of the marks in Icons as a hook of its own, for a mark that stands in
	// a row beside text rather than on a button: the arrow before a heading that
	// folds. A square of the side it is given, in a colour of the palette.
	class Iconhook : public Hook {
		private:
			Icons::Kind icon;
			unsigned int side;
			int color;

		public:
			Iconhook(HookGroup* group, Icons::Kind icon, unsigned int side,
					int color = Tokens::Fill::Mark) :
				Hook(group, 0, 0), icon(icon), side(side), color(color) {};

			Icons::Kind GetIcon() { return icon; };
			void SetIcon(Icons::Kind newIcon) { Lock(); icon = newIcon; Unlock(); };
			void SetColor(int newColor) { Lock(); color = newColor; Unlock(); };

			unsigned int GetXSize() { return side; };
			unsigned int GetYSize() { return side; };

			void OnDraw() {
				if (IsActive())
					Icons::Draw(icon, GetX(), GetY(), side, color);
			};
	};
};
