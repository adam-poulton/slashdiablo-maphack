#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "../Overlay.h"
#include "../Molecules/Buttonhook/Buttonhook.h"
#include "../Motion/Motion.h"
#include "MenuPlace.h"
#include "Submenu.h"

namespace Drawing {
	// A menu's rows, the space round them, and the least a menu is wide.
	#define MENU_ROW_HEIGHT		16
	#define MENU_PADDING		2
	#define MENU_MIN_WIDTH		90

	// A dialog's width, the space inside it, and the gap between its buttons.
	#define DIALOG_WIDTH		280
	#define DIALOG_PADDING		::Drawing::Tokens::Space::L
	#define DIALOG_LINE_HEIGHT	12
	#define DIALOG_BUTTON_GAP	::Drawing::Tokens::Space::S

	// How long a toast stays, in milliseconds, and how far above the foot of the
	// screen it is drawn: clear of the game's own panel there.
	#define TOAST_MS			2500
	#define TOAST_FROM_FOOT		130
	#define TOAST_PADDING		::Drawing::Tokens::Space::M

	// The least clear space between a row's label and its hotkey.
	#define MENU_HOTKEY_GAP		::Drawing::Tokens::Space::XL

	// The caret on a row with a submenu, against the far edge.
	#define MENU_CARET_SIZE		7

	// How long the mouse can be on another row before the submenu that is open
	// gives way to it, in milliseconds. The short way into a submenu is across the
	// corner of the rows below the one that opened it.
	#define MENU_STRAY_MS		200

	// One thing a menu offers. One that destroys something is written in red.
	//
	// One with options opens a submenu of them beside it, under a search, and what
	// picking one of those does is its own affair: the menu's own handler never
	// hears of the row.
	struct MenuItem {
		std::string label;
		bool enabled;
		bool danger;
		bool divided;			// a line over it, between it and another sort of thing to do
		std::string hotkey;		// what else does it, against the far edge

		std::vector<std::string> options;
		std::string searchHint, noneText;	// in the empty search box, and where a search finds nothing
		std::function<void(unsigned int)> onOption;

		MenuItem(std::string label, bool enabled = true, bool danger = false) :
			label(label), enabled(enabled), danger(danger), divided(false) {};

		MenuItem Divided() const { MenuItem item = *this; item.divided = true; return item; };

		MenuItem Opening(const std::vector<std::string>& choices, const std::string& hint,
				const std::string& none, std::function<void(unsigned int)> picked) const {
			MenuItem item = *this;
			item.options = choices;
			item.searchHint = hint;
			item.noneText = none;
			item.onOption = picked;
			return item;
		};

		bool HasSubmenu() const { return !options.empty(); };
	};

	// A short list of things to do, opened at a point: where the mouse was
	// right clicked, or under a button. Up only until one is picked, and sent
	// away by a press anywhere else or by Escape. A press on what it was opened
	// by sends it away and does nothing else, so that what opens it shuts it.
	// The arrows move down and up its rows, and Enter or Space picks the one
	// they are on.
	//
	// A row with a submenu opens it as soon as the mouse is on it, or with the
	// right arrow. It stays while the mouse is on that row, in the submenu or off
	// the menu altogether, and goes when the mouse settles on another row, or with
	// the left arrow while nothing is typed in it.
	//
	// It belongs to a screen rather than to a window, since it opens wherever
	// it is asked to and may hang past its window's edge. Whoever opens it says
	// what picking each row does, which is run with the other queued events.
	class Menuhook : public Hook, public Overlay {
		private:
			std::vector<MenuItem> items;
			std::function<void(unsigned int)> onPick;
			bool open;
			int pressed;	// the row the mouse went down on, or -1
			int keyed;		// the row the arrows are on, or -1
			MenuPlace::Rect anchor;	// what it was opened by, empty at a point

			std::unique_ptr<Submenu> submenu;	// made for the first menu with a row that has one
			int opened;				// the row whose submenu is open, or -1
			int seenX, seenY;		// where the mouse was when last drawn
			DWORD strayedAt;		// when it left that row for another, or 0

			MenuPlace::Rect Box();
			unsigned int RowTop(unsigned int row);
			bool InSubmenu(unsigned int x, unsigned int y);
			int RowAt(unsigned int x, unsigned int y);
			void Pick(int row);
			void PickOption(int option);
			void OpenSubmenu(int row);
			void CloseSubmenu();
			void FollowMouse();

		public:
			Menuhook(HookVisibility screen);

			// Opens with its corner at a point, pulled back where it would run
			// off the screen. Measures text, so from the draw thread.
			void Open(unsigned int x, unsigned int y, const std::vector<MenuItem>& choices,
				std::function<void(unsigned int)> picked);

			// Opens by whatever it was asked for from, without covering it, where
			// MenuPlace::By() says. From the draw thread, as Open() is.
			void OpenBy(Hook* anchor, unsigned int gap, const std::vector<MenuItem>& choices,
				std::function<void(unsigned int)> picked);
			void OpenBy(const MenuPlace::Rect& anchor, unsigned int gap, MenuPlace::Side side,
				const std::vector<MenuItem>& choices, std::function<void(unsigned int)> picked);
			void Close();
			bool IsOpen() { return open; };

			unsigned int GetXSize();
			unsigned int GetYSize();
			void OnDraw() {};
			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
			bool OnKey(bool up, BYTE key, LPARAM lParam);

			Hook* OverlayHook() { return this; };
			bool OverlayContains(unsigned int x, unsigned int y);
			bool OnMouseWheel(int notches, unsigned int x, unsigned int y);
			void DrawOverlay();
			void DismissOverlay() { Close(); };
	};

	// A question that has to be answered before anything else is done: a title,
	// what is being asked, and two buttons, in a panel in the middle of the
	// screen with everything behind it dimmed. For what cannot be undone, where
	// asking twice in the same place is too easy to answer without reading.
	//
	// The button that goes ahead is the primary, or in red for something that
	// destroys. Enter goes ahead, and Escape or the other button backs out. Only an
	// Enter pressed while the dialog is up answers it, since the press that led to
	// it, as of a chat command, is let go of after it has opened.
	//
	// A question with two ways to go ahead has a third button ahead of those, in
	// red: the way that loses something, as leaving without saving does.
	//
	// A question there to stop a mistake has only that button and the one that backs
	// out, which Enter then presses.
	//
	// What is asked is wrapped to the panel, and starts a new line after a '\n'. A
	// line that starts with a '\t' is one of a list: it has a dash, and what of it
	// is wrapped stands under its text.
	class Dialoghook : public Hook, public Overlay {
		private:
			enum Button { Back, Ahead, Instead, ButtonCount };

			std::string title, message;
			std::string labels[ButtonCount];	// empty where there is no such button
			bool danger, open;
			std::function<void()> onConfirm, onInstead;
			int pressed;	// the Button the mouse went down on, or -1
			bool enterDown;	// Enter went down while the dialog was up

			struct Line {
				std::string text;
				unsigned int inset;
				bool dashed;
			};
			std::vector<Line> lines;

			unsigned int ButtonWidth(int button);
			unsigned int ButtonX(int button);
			unsigned int ButtonY();
			int ButtonAt(unsigned int x, unsigned int y);
			void Open(const std::string& heading, const std::string& question);
			void Act(int button);

		public:
			Dialoghook(HookVisibility screen);

			// Measures text, so from the draw thread.
			void Ask(std::string heading, std::string question, std::string confirm, bool destroys,
				std::function<void()> confirmed);

			// With a second way to go ahead, named by instead. From the draw
			// thread, as Ask() is.
			void AskEither(std::string heading, std::string question, std::string confirm,
				std::string instead, std::function<void()> confirmed,
				std::function<void()> insteadChosen);

			// To stop a mistake: anyway names the way to go ahead all the same. From
			// the draw thread, as Ask() is.
			void Warn(std::string heading, std::string question, std::string anyway,
				std::function<void()> chosen);
			void Close();
			bool IsOpen() { return open; };

			unsigned int GetXSize() { return DIALOG_WIDTH; };
			unsigned int GetYSize();
			void OnDraw() {};
			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
			bool OnKey(bool up, BYTE key, LPARAM lParam);

			Hook* OverlayHook() { return this; };
			bool OverlayContains(unsigned int x, unsigned int y) { return true; };
			bool OverlayIsModal() { return true; };
			void DrawOverlay();
			void DismissOverlay() { Close(); };
	};

	// A line that says something was done, shown for a moment near the foot of
	// the screen and gone by itself: nothing to click, and nothing it stops.
	// One at a time, the latest replacing whatever was showing.
	class Toasthook : public Hook {
		private:
			static Toasthook* shared;

			std::string text;
			DWORD shownAt;
			Tween rise;

			Toasthook();

		public:
			static void Show(const std::string& said);

			unsigned int GetXSize();
			unsigned int GetYSize();
			void OnDraw();
	};
};
