#pragma once

#include "../../../Constants.h"
#include "../../Overlay.h"
#include "../../MapIcon/MapIcon.h"
#include "../../Molecules/Sliderhook/Sliderhook.h"
#include "../../Opacity/Opacity.h"

namespace Drawing {
	class Colorhook;

	class Colorhook : public Hook, public Overlay {
		private:
			// The picker's buttons, in the order they stand on their row.
			enum PickerButton { NoButton = -1, CancelButton = 0, DoneButton = 1 };

			std::string text;//Text to have linked
			unsigned int* currentColor;//Color that we will be changing

			//The colour's opacity in percent, and how finely it can be chosen. NULL
			//for a colour that is only ever drawn opaque, whose picker has no slider.
			unsigned int* currentOpacity;
			Opacity::Steps opacitySteps;

			//What the picker shows while it is up. Nothing reaches the colour until
			//Done, so whoever watches it never sees a choice half made, and Cancel
			//has nothing to put back.
			unsigned int draftColor, draftOpacity;
			bool draggingOpacity;
			PickerButton pressedButton;

			//Where the picker's parts were drawn, for hit testing them. Placed as
			//the picker is drawn, since text is measured only on the thread that
			//draws, and nothing is hit before the picker has been drawn once.
			bool placed;
			int pickerLeft, pickerTop;
			SliderLayout opacityAt;
			unsigned int buttonLeft[2], buttonWidth[2], buttonTop;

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

			void Init(unsigned int* color, const char* formatted);

			static void DrawSwatch(MapIcon::Icon swatch, int x, int y, unsigned int color,
				unsigned int opacity, Opacity::Steps steps, bool muted);

			//The palette entry under a point on screen, MapIcon::NoColor on the
			//cell for no colour, or -1 for nothing.
			int PaletteAt(int x, int y);
			PickerButton ButtonAt(int x, int y);

			//As tall as the rows it has to hold.
			unsigned int PickerHeight();
			void Place();

			void Open();
			void Done();
			void Cancel();
			void StepOpacity(int steps);
		public:
			//Two Hook Initializations; one for basic hooks, one for grouped hooks.
			Colorhook(HookVisibility visibility, unsigned int x, unsigned int y, unsigned int* color, std::string formatString, ...);
			Colorhook(HookGroup* group, unsigned int x, unsigned int y, unsigned int* color, std::string formatString, ...);

			std::string GetText() { return text; };
			void SetText(std::string newText);

			unsigned int GetColor() { return *currentColor; };
			void SetColor(unsigned int newColor);

			//The colour's opacity, and the steps it is chosen in. A colour given one
			//is shown at it beside its label and in the picker, which gains a
			//slider for it.
			unsigned int GetOpacity() { return currentOpacity ? *currentOpacity : Opacity::Full; };
			void SetOpacity(unsigned int* percent, Opacity::Steps steps);
			bool HasOpacity() { return currentOpacity != NULL; };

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
			bool OnKey(bool up, BYTE key, LPARAM lParam);
			bool IsFocusable() { return true; };
			void OnDraw();

			// The picker, which takes the whole screen while it is up: every click
			// is its own, and it is drawn over everything. Done or Enter keeps what
			// it shows; Cancel, a right click or Escape leaves the colour as it was.
			Hook* OverlayHook() { return this; };
			bool OverlayContains(unsigned int x, unsigned int y) { return true; };
			bool OverlayIsModal() { return true; };
			void DrawOverlay();
			void DismissOverlay() { Cancel(); };

			unsigned int GetXSize();
			unsigned int GetYSize();
	};
};
