#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include "../../Overlay.h"

namespace Drawing {
	class Inputhook;
	class Tooltiphook;

	// One thing a text box offers to finish what is being typed with.
	struct Completion {
		std::string label;			// what the list shows
		std::string detail;			// said beside it, dimmed
		int swatch = -1;			// a palette colour drawn ahead of the detail, or -1
		std::string help;			// what it does, in the tooltip beside the list

		std::string insert;			// put in place of what is being typed
		int id = -1;				// which it is, for whoever is told of it being picked
		unsigned int caret = 0;		// where the caret is left, from the start of insert

		// What is put in has a part still to fill, at the caret, which the list
		// is opened again to offer.
		bool more = false;
	};

	// What is being typed at the caret, and what it could be finished with: the
	// run of the text a completion takes the place of, and the completions,
	// best first. None where nothing is being typed that can be finished.
	struct Completions {
		unsigned int from = 0, length = 0;
		std::vector<Completion> offered;
	};

	// A list that hangs under a text box while something in it is being typed
	// that can be finished, as a token is, narrowing as more of it is typed.
	//
	// It opens as the text changes and leaves the caret in something that can be
	// finished, and goes as the caret leaves it. Up and down move through the
	// list, Enter or Tab finish with the one picked, a click finishes with the
	// one clicked, and Escape puts the list away until the text next changes.
	// Finishing with one that has more to fill opens the list again for it.
	// Beside it is what the one under the mouse does, or, with the mouse off the
	// list, the one picked.
	//
	// Built into the box's own group, after the box, and owned by it; it is not
	// laid out. It reads the box once a frame as it is drawn.
	class Completionhook : public Hook, public Overlay {
		public:
			typedef std::function<Completions(const std::string& text, unsigned int caret)> Source;

			Completionhook(Inputhook* box, Source source);
			~Completionhook();

			// Takes no room where it is built: it is drawn as an overlay.
			unsigned int GetXSize() { return 0; };
			unsigned int GetYSize() { return 0; };

			bool IsOpen() { return open; };

			// Told the id of what the box was finished with, along with the other
			// queued events. For a box that picks something by name.
			void SetOnPicked(std::function<void(int)> handler) { Lock(); onPicked = handler; Unlock(); };

			void OnDraw();
			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
			bool OnMouseWheel(int notches, unsigned int x, unsigned int y);
			bool OnKey(bool up, BYTE key, LPARAM lParam);

			Hook* OverlayHook() { return this; };
			bool OverlayContains(unsigned int x, unsigned int y);
			void DrawOverlay();
			void DismissOverlay() { SetOpen(false); };

		private:
			Inputhook* box;
			Source source;
			std::function<void(int)> onPicked;
			Tooltiphook* tip;

			bool open;
			Completions shown;
			std::vector<std::string> fitted;	// each label as drawn, cut to the most a row shows
			unsigned int picked;			// the one Enter would finish with
			unsigned int scroll;			// the first row shown

			// The box as last read, which is how an edit is told from the caret
			// only moving.
			std::string seenText;
			unsigned int seenCaret;

			// Where the list was put as it was last drawn, how wide each part of
			// a row is, and the room kept for the scrollbar, which stays once the
			// list has needed it until the list goes.
			unsigned int listX, listY, listWidth;
			unsigned int labelWidth, detailWidth;
			unsigned int barRoom;

			// The press went down on a row or the thumb, and which.
			int pressedRow;
			bool dragging;
			int dragOffset;
			int tipFor;						// the completion the tooltip was last filled for

			// The list is asked for, by Ctrl and the space bar or by finishing with
			// something that has more to fill, which is heard on the thread input
			// arrives on and acted on as the list is next drawn.
			std::atomic<bool> wantOpen;

			void SetOpen(bool now);
			void Read();
			void Measure();
			void Place();
			void Finish(unsigned int index);
			void Pick(int index);

			unsigned int VisibleRows();
			unsigned int MaxScroll();
			unsigned int RowHeight();
			unsigned int ListHeight();
			bool Scrolls();
			unsigned int BarLeft();
			unsigned int ThumbHeight();
			unsigned int ThumbTop();
			bool InBar(unsigned int x, unsigned int y);
			int RowAt(unsigned int x, unsigned int y);
	};
}
