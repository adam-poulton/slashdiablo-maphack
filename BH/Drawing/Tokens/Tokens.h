#pragma once
#include "../../Constants.h"

namespace Drawing {

// What BH's windows are drawn in and measured by: each colour, text role, font
// and step of spacing, said once. A control asks for the part something plays
// rather than for a colour or a number of its own, so that everything playing
// one part looks alike and all of it is retuned in one place.
//
// The numbers are ints, as a literal is, so one of them standing where a
// literal stood leaves signed and unsigned arithmetic around it as it was.
namespace Tokens {

	// What a box or a line is drawn in: an index into the game's palette. All of
	// them are from the part of the palette every act shares.
	//
	// A window is flat: its panel is black, and depth is said by tone rather
	// than by shading or by a frame. What stands on the panel is a step lighter
	// than it, what is in hand a step lighter again, and everything is edged in
	// one grey a pixel wide.
	namespace Fill {
		constexpr int Base = 0x00;		// black: a window's panel, and inside a boxed control
		constexpr int Raised = 0xB0;	// a window's title, and whatever hangs over a window
		constexpr int Well = 0xB3;		// a groove: slider rails, scrollbar tracks
		constexpr int Hover = 0xB5;		// under the mouse
		constexpr int Band = 0xB9;		// behind what is chosen, and what is being pressed
		constexpr int Rule = 0xBC;		// a line between two parts of a window
		constexpr int Edge = 0xC6;		// round a window, a box or a button
		constexpr int Mark = 0xD0;		// a thumb or an icon at rest
		constexpr int Lit = 0x20;		// white: a thumb held, an icon under the mouse

		constexpr int Accent = 0x0E;	// gold: what is showing or in force, and where the keyboard is
		constexpr int AccentLit = 0x6A;	// the accent under the mouse
		constexpr int AccentDim = 0x1A;	// a deeper gold: a fill with words on it, which the accent is too pale for
		constexpr int AccentDimLit = 0x0D;	// that fill under the mouse
		constexpr int AccentDeep = 0x07;	// that fill pressed
		constexpr int Danger = 0x0A;	// red
		constexpr int DangerDeep = 0x05;	// a dark red: a fill with words on it
		constexpr int Warning = 0x69;	// amber, well clear of the accent's gold

		// What says that something is on, and that it is off, as a switch does.
		// Whatever says so asks for these, so that all of it reads alike.
		constexpr int Success = 0x7D;	// a mid green
		constexpr int Inactive = Mark;
		constexpr int OnSuccess = 0xDD;	// a knob on the green: a light grey that stands clear of it

		constexpr int Selection = 0x8C;	// navy: behind selected text
	}

	// What text is drawn in, by the part the text plays.
	namespace Text {
		constexpr TextColor Body = White;			// something to read
		constexpr TextColor Muted = Grey;			// read second: a hint, a caption, a footer
		constexpr TextColor Title = White;			// a window's name, and a floating panel's
		constexpr TextColor TitleHover = Silver;

		constexpr TextColor Label = Silver;			// names a control, and is not clicked
		constexpr TextColor Value = Silver;			// what a field holds or a row names

		constexpr TextColor Action = Gold;			// clicked: a link, a tab, a control's own text
		constexpr TextColor ActionHover = Tan;
		constexpr TextColor Selected = White;		// the one chosen, held or being typed in

		constexpr TextColor Heading = Gold;			// over what it folds away
		constexpr TextColor HeadingHover = White;

		constexpr TextColor Disabled = Grey;		// switched off, and answering nothing
		constexpr TextColor Danger = Red;			// a problem, or an action that destroys
		constexpr TextColor OnAccent = White;		// on a fill of the accent
	}

	// Which of the game's fonts.
	namespace Type {
		constexpr int Body = 0;
		constexpr int Caption = 6;
	}

	// The steps clear space is measured in.
	namespace Space {
		constexpr int XXS = 2;
		constexpr int XS = 4;
		constexpr int S = 6;
		constexpr int M = 8;
		constexpr int L = 12;
		constexpr int XL = 16;
	}

	// How tall the things a panel is laid out from are.
	namespace Size {
		constexpr int Control = 14;		// a box or a button on a row beside other controls
		constexpr int ControlTall = 18;	// a button or a box standing on its own
		// A box whose text an icon goes ahead of, such as a dropdown of map
		// icons: the game's sprite with a pixel clear above and below it, and
		// odd, so an icon has a middle pixel to centre on. On a form its row is
		// a pixel clear of it above and below in turn.
		constexpr int ControlIcon = 27;
		constexpr int PadBox = 6;		// either side of the text in a box
		constexpr int PadButton = 8;	// either side of a button's label, or a tab's
		constexpr int RowForm = 22;		// a row of a form: a label and its control
		constexpr int RowIcon = 28;		// a row carrying one of the game's sprites
	}
}

}
