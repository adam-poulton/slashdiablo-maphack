#pragma once

#include <string>
#include "../../../Constants.h"
#include "../../Hook.h"
#include "../../Atoms/Texthook/TextMetrics.h"
#include "../../Atoms/Icons/Icons.h"

namespace Drawing {
	// Space kept between the edge and the mark inside it, as a share of the
	// button. A mark inset by a fixed number of pixels is most of a large button
	// and almost nothing of a small one.
	#define BUTTON_ICON_DIVISOR		4
	#define BUTTON_ICON_MIN_INSET	2

	// Space kept either side of a button's label, inside its edge.
	#define BUTTON_LABEL_PADDING	::Drawing::Tokens::Size::PadButton

	// A button: a square one with a mark in the middle, or one as wide as the
	// label it carries.
	//
	// What a button is for is its variant, and that is what it is drawn as. A
	// primary is filled in the accent: a view has one at most, the action that
	// finishes what the view is for. A secondary is edged, and is every other
	// action. A tertiary is a label and nothing else, for an action that sits
	// among text. A danger is edged and lettered in red, for an action that
	// destroys something.
	//
	// Every variant is lifted under the mouse and darkened while the button is
	// held on it, and edged in the accent while the keyboard is on it.
	//
	// A square one says what it is by its mark rather than by text, which is
	// what lets it sit on a row beside a search box without taking width from
	// it. One that opens something can be held down with SetPressed for as long
	// as that something is open, and its mark's colours are the owner's to set,
	// for a mark that says something by its colour.
	class Buttonhook : public Hook {
		public:
			enum Variant { Secondary, Primary, Tertiary, Danger };

		private:
			Icons::Kind icon;
			unsigned int size;
			bool pressed;
			Variant variant;

			// Palette indices rather than TextColors, since the mark is drawn
			// from boxes and lines and those take the palette directly.
			unsigned int color, hoverColor;

			// Empty for a button that carries a mark.
			std::string label;

		public:
			Buttonhook(HookVisibility visibility, unsigned int x, unsigned int y,
				unsigned int size, Icons::Kind icon);
			Buttonhook(HookGroup* group, unsigned int x, unsigned int y,
				unsigned int size, Icons::Kind icon);

			// A button with a label in place of a mark: as tall as asked, and as
			// wide as its label and the space either side of it.
			Buttonhook(HookGroup* group, unsigned int x, unsigned int y,
				unsigned int height, std::string label);

			std::string GetLabel() { return label; };
			void SetLabel(std::string newLabel) { Lock(); label = newLabel; Unlock(); };

			Variant GetVariant() { return variant; };
			void SetVariant(Variant newVariant) { Lock(); variant = newVariant; Unlock(); };

			Icons::Kind GetIcon() { return icon; };
			void SetIcon(Icons::Kind newIcon) { Lock(); icon = newIcon; Unlock(); };

			// One number sizes it: the side of a square button, and the height
			// of one with a label. Matching the height of whatever it
			// sits beside is what makes it look like part of that row.
			unsigned int GetXSize();
			unsigned int GetYSize() { return size; };

			// A label is drawn in the middle of the button's height, and a mark
			// about the same middle, so this is where a line of text beside the
			// button has to be for the two to read as one line.
			unsigned int GetTextInset() {
				return size > (unsigned int)BodyTextHeight ? (size - BodyTextHeight) / 2 : 0;
			};
			void SetSize(unsigned int newSize) { Lock(); size = newSize; Unlock(); };

			// Whether the button draws as held. Set by the owner rather than
			// toggled here: what a press means is the owner's to decide, and a
			// button that latched itself would be wrong for one that does not.
			bool IsHeld() { return pressed; };
			void SetPressed(bool state) { Lock(); pressed = state; Unlock(); };

			unsigned int GetColor() { return color; };
			void SetColor(unsigned int newColor) { Lock(); color = newColor; Unlock(); };

			unsigned int GetHoverColor() { return hoverColor; };
			void SetHoverColor(unsigned int newColor) { Lock(); hoverColor = newColor; Unlock(); };

			// A button with a label drawn at a place, for something that is not
			// made of hooks to offer one: a dialog's buttons are its own to place
			// and to hit test.
			static void Paint(unsigned int x, unsigned int y, unsigned int width, unsigned int height,
				const std::string& label, Variant variant, bool hovered, bool down);

			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
			bool IsFocusable() { return true; };
			bool MarksOwnFocus() { return true; };
			void OnDraw();
	};
};
