#pragma once

#include "../../../Constants.h"
#include "../../Overlay.h"
#include "../../MapIcon/MapIcon.h"

namespace Drawing {
	class Colorhook;

	class Colorhook : public Hook, public Overlay {
		private:
			std::string text;//Text to have linked
			unsigned int* currentColor;//Color that we will be changing

			//The label's own colours, as against the colour being edited. A colour
			//is a setting like any other and its name is read down a panel with the
			//rest of them, so what its label is drawn in cannot be its own affair.
			TextColor textColor, hoverColor, disabledColor;

			//What the colour is shown as beside the label and in the picker: the
			//shape it colours, where it colours one, so the colour is seen as it
			//will be used.
			MapIcon::Icon swatch;

			//Whether MapIcon::NoColor can be chosen as well as the palette's colours.
			bool allowNone;

			static void DrawSwatch(MapIcon::Icon swatch, int x, int y, unsigned int color,
				bool muted);

			//The palette entry under a point on screen, MapIcon::NoColor on the
			//cell for no colour, or -1 for nothing.
			int PaletteAt(int x, int y);
		public:
			//Two Hook Initializations; one for basic hooks, one for grouped hooks.
			Colorhook(HookVisibility visibility, unsigned int x, unsigned int y, unsigned int* color, std::string formatString, ...);
			Colorhook(HookGroup* group, unsigned int x, unsigned int y, unsigned int* color, std::string formatString, ...);

			std::string GetText() { return text; };
			void SetText(std::string newText);

			unsigned int GetColor() { return *currentColor; };
			void SetColor(unsigned int newColor);

			TextColor GetTextColor() { return textColor; };
			void SetTextColor(TextColor newColor);

			TextColor GetHoverColor() { return hoverColor; };
			void SetHoverColor(TextColor newColor);

			TextColor GetDisabledColor() { return disabledColor; };
			void SetDisabledColor(TextColor newColor);

			MapIcon::Icon GetSwatch() { return swatch; };
			void SetSwatch(MapIcon::Icon newSwatch);

			bool GetAllowNone() { return allowNone; };
			void SetAllowNone(bool allowed) { Lock(); allowNone = allowed; Unlock(); };

			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
			bool OnRightClick(bool up, unsigned int x, unsigned int y);
			bool IsFocusable() { return true; };
			void OnDraw();

			// The picker, which takes the whole screen while it is up: every click
			// is its own, a right click or Escape closes it, and it is drawn over
			// everything.
			Hook* OverlayHook() { return this; };
			bool OverlayContains(unsigned int x, unsigned int y) { return true; };
			bool OverlayIsModal() { return true; };
			void DrawOverlay();
			void DismissOverlay() { Overlays::Close(this); };

			unsigned int GetXSize();
			unsigned int GetYSize();
	};
};
