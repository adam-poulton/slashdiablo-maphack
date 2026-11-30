#pragma once
#include "../Hook.h"
#include "../Atoms/Boxhook/Boxhook.h"

namespace Drawing {
	// How thick a divider is drawn.
	#define DIVIDER_WIDTH	1

	// A line between two parts of a window: down the gap between two panes, or
	// across between a list and what is under it. It has a thickness and no
	// length of its own, and is as long as whatever lays it out makes it, so it
	// goes in a row or a column stretched across it.
	class Dividerhook : public Hook {
		private:
			bool upright;
			unsigned int length;

		public:
			Dividerhook(HookGroup* group, bool upright) :
				Hook(group, 0, 0), upright(upright), length(0) {};

			unsigned int GetXSize() { return upright ? DIVIDER_WIDTH : length; };
			unsigned int GetYSize() { return upright ? length : DIVIDER_WIDTH; };
			unsigned int GetNaturalXSize() { return upright ? DIVIDER_WIDTH : 0; };
			unsigned int GetNaturalYSize() { return upright ? 0 : DIVIDER_WIDTH; };
			void Resize(unsigned int width, unsigned int height) {
				Lock();
				length = upright ? height : width;
				Unlock();
			};

			void OnDraw() {
				if (IsActive())
					Boxhook::Draw(GetX(), GetY(), GetXSize(), GetYSize(), Tokens::Fill::Rule, BTNormal);
			};
	};
};
