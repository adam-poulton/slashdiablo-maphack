#pragma once
#include "Flexhook.h"
#include "../Motion/Fold.h"

namespace Drawing {
	// A column that folds away under its heading (Sectionhook). It asks for as
	// much height as its fold has room for, so whatever is laid under it slides
	// up as it shuts and down as it opens, and shows those of its rows that are
	// whole in the height it is given. Its children are laid out as though it
	// were open throughout.
	class Foldhook : public Flexhook {
		private:
			Fold* fold;

		public:
			Foldhook(HookGroup* group, Fold* fold) : Flexhook(group, Column), fold(fold) {};

			unsigned int GetNaturalYSize() { return (unsigned int)fold->Room((int)Flexhook::GetNaturalYSize()); };
			unsigned int GetMinYSize() { return (unsigned int)fold->Room((int)Flexhook::GetMinYSize()); };
			unsigned int GetHeightFor(unsigned int width) {
				return (unsigned int)fold->Room((int)Flexhook::GetHeightFor(width));
			};

			void LayOut() {
				Flexhook::LayOut();
				ShowTo((int)GetYSize());
			};
			void OnDraw() {
				if (!IsActive())
					return;
				LayOut();
				Flexhook::OnDraw();
			};
	};
};