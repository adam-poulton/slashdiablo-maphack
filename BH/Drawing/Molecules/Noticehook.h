#pragma once
#include <string>
#include <vector>
#include "../Hook.h"

namespace Drawing {
	// How tall a progress bar is drawn.
	#define PROGRESS_HEIGHT		5

	// Space kept inside a banner round its text, and how wide the mark down its
	// near edge is.
	#define BANNER_PADDING		::Drawing::Tokens::Space::S
	#define BANNER_MARK			2
	#define BANNER_LINE_HEIGHT	12

	// How far down its line a banner's text is drawn: the font's letters stand in the
	// top of a line, and would sit above the middle of the band.
	#define BANNER_TEXT_DROP	2

	// The icon a warning starts with. Odd, so it has a middle column.
	#define BANNER_ICON			11

	// How far along something is: a groove filled in the accent for the part
	// done, and in the colour of success once it is all done. As long as
	// whatever lays it out makes it.
	class Progresshook : public Hook {
		private:
			unsigned int part, whole;
			unsigned int length;

		public:
			Progresshook(HookGroup* group, unsigned int x, unsigned int y, unsigned int length);

			void SetProgress(unsigned int done, unsigned int outOf);

			unsigned int GetXSize() { return length; };
			unsigned int GetYSize() { return PROGRESS_HEIGHT; };
			unsigned int GetNaturalXSize() { return 0; };
			void Resize(unsigned int width, unsigned int height) { Lock(); length = width; Unlock(); };
			void OnDraw();
	};

	// Something a panel has to say about itself, where the reader is already
	// looking: that a file could not be saved, that a change is waiting. A band
	// on the raised tone with a mark down its near edge in the colour of what
	// kind of thing it says, and its text wrapped to the width it is given. One
	// that says something went wrong is red all over, so it is not read past. A
	// warning, for what is set but has no effect as things stand, starts with an
	// icon.
	class Bannerhook : public Hook {
		public:
			enum Tone { Info, Success, Warning, Danger };

		private:
			std::string text;
			Tone tone;
			unsigned int width;

			// How far in from the near edge the text starts.
			unsigned int TextInset();
			std::vector<std::string> Lines(unsigned int across);

		public:
			Bannerhook(HookGroup* group, unsigned int x, unsigned int y, std::string text,
				Tone tone = Info);

			void SetText(std::string newText) { Lock(); text = newText; Unlock(); };
			void SetTone(Tone newTone) { Lock(); tone = newTone; Unlock(); };

			unsigned int GetXSize() { return width; };
			unsigned int GetYSize();
			unsigned int GetNaturalXSize() { return 0; };
			unsigned int GetHeightFor(unsigned int across);
			void Resize(unsigned int newWidth, unsigned int height) { Lock(); width = newWidth; Unlock(); };
			void OnDraw();
	};

	// What a panel shows in place of its contents while it has none: a line or
	// two in the middle of the room it is given, dim, saying why it is empty or
	// what would fill it.
	class Emptyhook : public Hook {
		private:
			std::string text;
			unsigned int width, height;

		public:
			Emptyhook(HookGroup* group, unsigned int x, unsigned int y, std::string text);

			void SetText(std::string newText) { Lock(); text = newText; Unlock(); };

			unsigned int GetXSize() { return width; };
			unsigned int GetYSize() { return height; };
			unsigned int GetNaturalXSize() { return 0; };
			unsigned int GetNaturalYSize() { return 0; };
			void Resize(unsigned int newWidth, unsigned int newHeight) {
				Lock();
				width = newWidth;
				height = newHeight;
				Unlock();
			};
			void OnDraw();
	};
};
