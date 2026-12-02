#pragma once
#include <string>
#include "SliderRange.h"
#include "../../Hook.h"

namespace Drawing {
	// A number chosen by dragging a thumb along a rail, with the value written
	// beside it. Every position on the rail is a value the setting will take, so
	// unlike a box there is nothing to type that the setting cannot use and no
	// value it can be left holding that it cannot recover from.
	//
	// That is the reason to have it rather than the look of it: a number box takes
	// whatever is typed and only finds out afterwards whether it was usable, while
	// a slider is bounded by construction.

	// The rail, and the thumb that runs along it. The thumb stands taller than the
	// rail so it reads as something sitting on top of it rather than as a lit
	// section of it. Palette indices are from the same set the scrollbar uses.
	#define SLIDER_RAIL_HEIGHT		5
	#define SLIDER_THUMB_WIDTH		7
	#define SLIDER_THUMB_HEIGHT		11
	#define SLIDER_RAIL_COLOR		::Drawing::Tokens::Fill::Well
	#define SLIDER_FILL_COLOR		::Drawing::Tokens::Fill::Accent
	#define SLIDER_THUMB_COLOR		::Drawing::Tokens::Fill::Mark
	#define SLIDER_THUMB_LIT		::Drawing::Tokens::Fill::Lit

	// Room above and below the line of text, as the other boxed controls keep it.
	#define SLIDER_PADDING_TOP		3
	#define SLIDER_PADDING_BOTTOM	1

	// Between the end of the rail and the value written after it.
	#define SLIDER_READOUT_GAP		::Drawing::Tokens::Space::S

	// What the readout says in place of a number while the slider is switched off,
	// which is the only thing on the row that can say so: a greyed number still
	// reads as the value in force.
	#define SLIDER_OFF_TEXT			"Off"

	// Where a slider's parts fall, for one laid out at a place and a width: the
	// rail from the left, and the value written against the right edge. Shared by
	// the hook and by whatever paints a slider it does not own as a hook, as the
	// colour picker does its opacity, so none of them can disagree about where a
	// value sits.
	struct SliderLayout {
		unsigned int x, y, width, height;
		unsigned int readoutWidth;	// the widest the value will ever be written

		SliderLayout() : x(0), y(0), width(0), height(0), readoutWidth(0) {};
		SliderLayout(unsigned int x, unsigned int y, unsigned int width,
				unsigned int height, unsigned int readoutWidth) :
			x(x), y(y), width(width), height(height), readoutWidth(readoutWidth) {};

		unsigned int RailWidth() const;
		unsigned int RailTop() const;
		unsigned int Travel() const;
		unsigned int ThumbLeft(const SliderRange& range, unsigned int value) const;
		unsigned int ThumbTop() const;

		// The rail's full width and the thumb's height standing over it, so the
		// whole of what is drawn takes the click rather than the rail alone.
		bool Contains(unsigned int px, unsigned int py) const;

		// The value with the middle of the thumb under the cursor. The thumb is a
		// few pixels wide, so holding it wherever the drag started would only ever
		// put the value one step away from the one being pointed at.
		unsigned int ValueAt(const SliderRange& range, unsigned int mouseX) const;
	};

	class Sliderhook : public Hook {
		private:
			unsigned int* value;
			bool* onOff;			// the switch, or NULL for a rail on its own
			SliderRange range;
			std::string unit;		// written after the number, "" for none
			unsigned int xSize;
			unsigned int font;
			bool dragging;

			// Follows the cursor, in whole steps. Rounds at the halfway point of a
			// step's worth of travel, so the thumb turns over where it looks like
			// it should.
			void DragTo(unsigned int mouseX);

			void Init(unsigned int width, unsigned int* target,
				const std::string& suffix);

			SliderLayout Layout();

		public:
			// How tall a slider is whose value is written in the font.
			static unsigned int HeightFor(unsigned int font);

			// A slider drawn at a place, for something that is not made of hooks to
			// offer one. Live is whether the value is in force and can be moved;
			// lit is whether the thumb is held or under the mouse.
			static void Paint(const SliderLayout& at, const SliderRange& range,
				unsigned int value, const std::string& readout, unsigned int font,
				bool live, bool lit);

			Sliderhook(HookVisibility visibility, unsigned int x, unsigned int y,
				unsigned int xSize, unsigned int* value, unsigned int min,
				unsigned int max, unsigned int step, std::string unit = "");
			Sliderhook(HookGroup* group, unsigned int x, unsigned int y,
				unsigned int xSize, unsigned int* value, unsigned int min,
				unsigned int max, unsigned int step, std::string unit = "");

			// Tells the slider which bool holds whether its value applies at all.
			// The box for it is drawn by the row; what the slider does with it is
			// go inert and say so. A slider without one is always on.
			void SetSwitch(bool* state);
			bool HasSwitch() const { return onOff != NULL; };

			// Whether the value is in force. True for a slider with no switch.
			bool IsOn() const { return !onOff || *onOff; };

			// Flips the switch, for whoever drives the row from the keyboard.
			void Flip();

			// Puts the value on a step and inside the range. The value belongs to a
			// module, which reads it from the config and can be handed anything at
			// all, so the slider does not assume it was left one it can draw.
			void Snap();

			// Moves by whole steps, for the arrow keys. Signed: negative is towards
			// the minimum.
			//
			// The wheel is deliberately not one of these. A slider is laid out in
			// a scrolling list, and a hook that took the wheel would adjust the
			// value of whichever one the cursor happened to be resting on instead
			// of scrolling the list past it.
			void Step(int steps);

			unsigned int GetValue() const { return value ? *value : range.min; };
			const SliderRange& GetRange() const { return range; };

			// What the value reads as, which is the number and its unit. Public so
			// that whoever lays the slider out can size a column to it.
			std::string Readout(unsigned int raw) const;

			// Where the number is written, and therefore how much of the hook is
			// left for the rail. Measured for the largest value the slider will
			// take rather than the one it is showing, so the rail does not breathe
			// as the thumb is dragged along it. Public so that sliders laid out
			// one above another can be given rails of one length.
			unsigned int ReadoutWidth();

			unsigned int GetFont() { return font; };
			void SetFont(unsigned int newFont) { Lock(); font = newFont; Unlock(); };

			unsigned int GetXSize() { return xSize; };
			void SetXSize(unsigned int size) { Lock(); xSize = size; Unlock(); };

			// A rail is as long as it is made.
			unsigned int GetNaturalXSize() { return 0; };
			void Resize(unsigned int width, unsigned int height) { if (width != xSize) SetXSize(width); };

			unsigned int GetYSize();
			unsigned int GetTextInset() { return SLIDER_PADDING_TOP; };

			// The rail and the thumb on it, as Layout() places them.
			unsigned int RailLeft() { return GetX(); };
			unsigned int RailWidth();
			unsigned int RailTop();
			unsigned int Travel();
			unsigned int ThumbLeft();
			unsigned int ThumbTop();

			// True while the thumb is held, which is what tells the panel around it
			// that the gesture is the slider's rather than a click on the row.
			bool IsDragging() { return dragging; };

			bool OnLeftClick(bool up, unsigned int x, unsigned int y);

			// With the keyboard on the slider, the left and right arrows move it
			// a step. Nothing else is taken: a click has no one meaning on a rail.
			bool IsFocusable() { return true; };
			bool OnFocusKey(bool up, BYTE key);
			void OnDraw();

			bool InHook(unsigned int nx, unsigned int ny);
	};
};
