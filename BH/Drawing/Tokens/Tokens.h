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

	// What a box or a line is drawn in: an index into the game's palette.
	//
	// A window's panel is solid black, so anything that has to read against it
	// is filled in a tone of its own rather than shaded. The well and the band
	// are from the grey ramp that ends at the edge's grey.
	namespace Fill {
		constexpr int Base = 0x00;		// black: a window's panel, and inside a boxed control
		constexpr int Well = 0xB1;		// a groove: slider rails, scrollbar tracks
		constexpr int Band = 0xB5;		// behind the row in hand
		constexpr int Rule = 0x05;		// dark red: a line between two parts of a window
		constexpr int Edge = 0xD0;		// grey: an edge, and a thumb or a mark at rest
		constexpr int Lit = 0x20;		// white: a thumb held, a mark under the mouse
		constexpr int Accent = 0x0D;	// gold: the mark on what is showing or in force
		constexpr int AccentLit = 0x0C;	// that mark under the mouse
		constexpr int Danger = 0x0A;	// red

		// What says that something is on, and that it is off: the fill of a
		// switch and the mark on a row that reports the same thing. Whatever
		// says so asks for these, so that all of it reads alike.
		constexpr int Success = 0x7D;	// a mid green
		constexpr int Inactive = Edge;
		constexpr int OnSuccess = 0xDD;	// a knob on the green: a light grey that stands clear of it

		constexpr int Selection = 0x8C;	// navy: behind selected text
	}

	// What text is drawn in, by the part the text plays.
	namespace Text {
		constexpr TextColor Body = White;			// something to read
		constexpr TextColor Muted = Grey;			// read second: a hint, a caption, a footer
		constexpr TextColor Title = White;			// a window's name, and a floating panel's
		constexpr TextColor TitleHover = Silver;

		constexpr TextColor Label = Gold;			// names a control, and is not clicked
		constexpr TextColor Value = Silver;			// what a field holds or a row names

		constexpr TextColor Action = Gold;			// clicked: a link, a tab, a control's own text
		constexpr TextColor ActionHover = Tan;
		constexpr TextColor Selected = White;		// the one chosen, held or being typed in

		constexpr TextColor Heading = Gold;			// over what it folds away
		constexpr TextColor HeadingHover = White;

		constexpr TextColor Disabled = Grey;		// switched off, and answering nothing
		constexpr TextColor Danger = Red;			// a problem, or an action that destroys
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
		constexpr int ControlTall = 18;	// a button or a box standing on its own
		constexpr int RowForm = 22;		// a row of a form: a label and its control
		constexpr int RowIcon = 28;		// a row carrying one of the game's sprites
	}
}

}
