#pragma once
#include <vector>
#include "Hook.h"

namespace Drawing {
	// Something drawn over what is laid out around it: an open dropdown's list,
	// the colour picker, a list hanging over a panel. Each belongs to a hook,
	// which is what says where it is, which window and screen it is on, and
	// what hears the input that lands on it.
	//
	// One place knows which of them are up, so that being drawn last, being
	// offered input first, hiding what is under it from the mouse and going
	// away at a press elsewhere are done one way for all of them.
	class Overlay {
		public:
			virtual Hook* OverlayHook() = 0;

			// Whether it covers a point of the screen.
			virtual bool OverlayContains(unsigned int x, unsigned int y) = 0;

			virtual void DrawOverlay() = 0;

			// Up only for as long as it is being used: it is in front of every
			// other overlay's input, and a press anywhere else or Escape sends
			// it away. One that is not stays until whoever put it up takes it
			// down, and is clicked like anything else in its window.
			virtual bool OverlayIsTransient() { return true; };

			// Takes every click and key while it is up, wherever they land, and
			// is drawn over every window rather than over its own.
			virtual bool OverlayIsModal() { return false; };

			// Told to go away. Asked only of a transient one.
			virtual void DismissOverlay() {};

		protected:
			// Takes itself back out of the ones that are up.
			~Overlay();
	};

	class Overlays {
		private:
			// In the order they went up, so the last is the one in front.
			static std::vector<Overlay*> open;

			// The ones a window's pass has drawn this frame, which the pass
			// over everything then leaves alone.
			static std::vector<Overlay*> drawn;

			static bool IsUp(Overlay* overlay);

		public:
			static void Open(Overlay* overlay);
			static void Close(Overlay* overlay);
			static bool IsOpen(Overlay* overlay);

			// The transient overlay in front on a screen, or NULL.
			static Overlay* Top(HookVisibility screen);

			// Whether a dropdown, a picker or anything else of the moment is up.
			static bool AnyTransient();

			// Draws what hangs over a window, straight after the window itself,
			// so that a window in front of that one is drawn over it in turn.
			static void DrawOver(HookGroup* window);

			// Draws the rest, over everything on the screen: what belongs to no
			// window, and whatever takes the whole screen for itself. Also where
			// one whose hook has stopped being drawn is sent away.
			static void DrawFront(HookVisibility screen);

			// Whether an overlay that is not the hook's own lies over a point of
			// it. One whose window is behind another there covers nothing of
			// that window.
			static bool Covers(Hook* below, unsigned int x, unsigned int y);

			// Whether any overlay up on a screen lies over a point of it.
			static bool At(HookVisibility screen, unsigned int x, unsigned int y);
	};
};
