#pragma once

#include <Windows.h>
#include <functional>
#include <string>
#include <list>
#include "../Hook.h"
#include "../Molecules/Buttonhook/Buttonhook.h"
#include "../Motion/Motion.h"

namespace Drawing {
	class UI;
	class UITab;
	class Flexhook;
	class Iconhook;
	class Inputhook;
	class Texthook;
	class Tooltiphook;

	// Window chrome: the title bar across the top, the row of tab headings under
	// it, an optional search box below that, and an optional footer line along
	// the bottom. A tab measures itself against the window less all four.
	#define TITLE_BAR_HEIGHT 15

	// The button at the end of the title bar, the mark in it, and how far the
	// button stands in from the window's edge.
	#define TITLE_BUTTON_SIZE	11
	#define TITLE_BUTTON_MARK	7
	#define TITLE_BUTTON_INSET	::Drawing::Tokens::Space::XXS
	// A tab heading is as tall as a button standing on its own, with its label
	// in the middle of it as a button's is, which leaves clear space between the
	// label and the accent along the tab's foot.
	#define TAB_HEIGHT			::Drawing::Tokens::Size::ControlTall
	#define UI_TAB_LABEL_TOP	((TAB_HEIGHT - ::Drawing::BodyTextHeight) / 2)
	#define UI_TAB_MARK 2		// how deep the accent along the foot of the tab in front is
	#define MINIMIZED_Y_POS 585
	#define MINIMIZED_X_POS 234

	// The inset kept down either side of a window's contents, and the spacing of
	// the search and footer bands the window draws around whichever panel is in
	// front. The window owns the bands, so every panel is laid out to these.
	#define UI_CONTENT_MARGIN	::Drawing::Tokens::Space::S
	#define SEARCH_BAND_TOP		3	// tab row to search box
	#define SEARCH_BAND_GAP		7	// search box to contents
	#define SEARCH_BUTTON_GAP	::Drawing::Tokens::Space::XS	// search box to the button beside it
	#define FOOTER_PADDING		::Drawing::Tokens::Space::S	// over and under what is in the footer
	#define FOOTER_ROW_HEIGHT	::Drawing::Tokens::Size::ControlTall
	#define FOOTER_RULE_CLEARANCE	::Drawing::Tokens::Space::S	// a scrollbar or divider run down a panel, to the footer's rule
	#define FOOTER_GAP			::Drawing::Tokens::Space::L	// between the things said in the footer
	#define FOOTER_TICK_SIZE	11	// which draws it as tall as the capitals beside it
	#define TITLE_SUBTITLE_GAP	::Drawing::Tokens::Space::S	// title bar name to the subtitle beside it

	// A window that has never been sized takes a share of the canvas rather than
	// a fixed number of pixels. What the game reports is its own render
	// resolution, which a resolution mod raises and a glide wrapper merely
	// upscales, so there is no one sensible pixel default. Never smaller than the
	// size the window asked for.
	#define UI_DEFAULT_WIDTH_PCT	25
	#define UI_DEFAULT_HEIGHT_PCT	40

	// The grip in the bottom right corner that resizes the window, and how small
	// a window may be dragged. The minimum has to leave room below the chrome for
	// a tab to have any height at all, since a tab measures itself against the
	// window. A window may raise its own: one minimum for every window is how two
	// windows with different contents come to disagree about it.
	#define RESIZE_GRIP_SIZE		12
	#define UI_MIN_WIDTH			350
	#define UI_MIN_CONTENT_HEIGHT	60

	// The bands a window draws around its panels. A group of their own rather
	// than the window itself, because UI::IsActive() means "has focus": the
	// search box has to keep taking input while the window is merely unfocused,
	// and has to stop taking it while the window is collapsed or hidden.
	//
	// The group's box is the window's content area, inset by the margin, so a
	// hook aligned Right within it lands on the margin rather than flush against
	// the frame.
	class UIChrome : public HookGroup {
		private:
			UI* ui;
		public:
			UIChrome(UI* owner) : ui(owner) {};

			unsigned int GetX();
			unsigned int GetY();
			unsigned int GetXSize();
			unsigned int GetYSize();
			bool IsActive();
			HookVisibility GetVisibility();
			bool IsCoveredAt(unsigned int x, unsigned int y);
			HookGroup* GetWindow();
	};

	class UI : public HookGroup {
		private:
			static std::list<UI*> UIs;
			static bool fadeWithoutFocus;
			unsigned int x, y, xSize, ySize, zOrder;//Position and Size and Order
			unsigned int minimizedX, minimizedY;//Position when minimized
			bool active, minimized, dragged, visible;//If UI is active or minimized or dragged
			unsigned int dragX, dragY;//Position where we grabbed it.
			unsigned int startX, startY;//Position where we grabbed it.
			bool resizable;//Whether the window offers a resize grip at all

			// Which screen this window is drawn and clicked on. A window says
			// nothing about it and is a window for inside a game.
			HookVisibility visibility;
			bool resizing;//Corner grip held by the mouse

			// Whether the left button went down on the button that puts the
			// window away, which is what a release on it then acts on.
			bool closePressed;

			// Whether the right button went down on the title bar, which a
			// release there then puts the window away for.
			bool titleRightPressed;

			// Whether the window is a bar on screen while it is collapsed, or
			// nothing at all.
			bool hasBar;

			// What opening the bar does in place of opening the window, for a bar
			// that stands for something else.
			std::function<void()> onBarOpened;

			// What a collapsed bar asks for is not what a button asks for, so the
			// bar under the mouse says so. One tip between all the windows, since
			// the mouse is on one bar at a time.
			static Tooltiphook* chipTip;
			static UI* chipTipFor;
			void ShowChipTip(bool show, unsigned int x, unsigned int y, unsigned int width);
			unsigned int resizeGrabX, resizeGrabY;//Corner to grab point, in pixels
			std::string name;//Name of the UI, as drawn in its title bar
			std::string subtitle;//Drawn after the name, in grey, when there is one
			std::string configKey;//Section of UI.ini the window is remembered under
			UITab* currentTab;//Current tab open at the time.

			// How far in from the window's left the accent under the tab in front
			// is drawn: it slides from the tab that was in front to the one that is,
			// and keeps to that tab as the window is resized.
			Tween tabMark;
			UITab* markedTab;//The tab the accent was last drawn under, never read through

			// Whether the tab row is drawn while the window has a single tab.
			bool loneTabShown;
			CRITICAL_SECTION crit;//Critical section

			// Smallest this particular window may be dragged to, or 0 to take the
			// shared default.
			unsigned int minXOverride, minYOverride;

			// The size asked for at construction, and whether UI.ini had one to
			// override it. Without a remembered size the default is worked out
			// from the canvas, which is not known until the game reports it.
			unsigned int askedXSize, askedYSize;
			bool sizeRemembered, sizeResolved;

			// The optional bands. Each is NULL until switched on, and a band that
			// is off takes no height, so a window wanting neither is laid out
			// exactly as it always was.
			UIChrome* chrome;
			Inputhook* searchBox;

			// The footer's row: what the window says of itself, what the panel in
			// front says, and at the far end that something was changed, with the
			// button that puts it back. What is in hand takes that end while there
			// is such a thing.
			Flexhook* footer;
			Texthook* footerNote;
			Texthook* footerStatus;
			Flexhook* footerUpdated;
			Iconhook* footerMark;
			Texthook* footerUpdatedText;
			Buttonhook* footerRevert;
			Buttonhook* footerSave;
			Flexhook* footerInHand;
			Texthook* footerInHandText;
			Buttonhook* footerInHandBack;
			Buttonhook* footerInHandKeep;
			bool footerUpdatedSaid, footerInHandSaid;
			void ShowFooterEnd();

			// Asked before the window's own button or a right click on its bar
			// puts it away, which it does only where this answers true.
			std::function<bool()> mayClose;
			void CloseAsked();

			// A square button on the end of the search row, and what to do when
			// it is clicked. The search box gives up its width to it, so a
			// window without one is laid out exactly as it always was.
			Buttonhook* searchButton;
			std::function<void()> onSearchButton;

			// Room kept clear under the search box for whatever the window's
			// owner draws there. The window only holds the space: what goes in
			// it belongs to the owner, which is what keeps a control made of
			// stats out of a class that draws frames.
			unsigned int searchExtraHeight;

			// Size the bands were last placed against, so a resize is noticed.
			unsigned int chromeWidth, chromeHeight;

			void EnsureInBounds();

			// Takes a share of the canvas the first time there is a canvas to take
			// a share of, for a window UI.ini had no size for.
			void ResolveDefaultSize();

			// The width of the collapsed title bar's text, and the drawing of it. A
			// collapsed window is as wide as its text, so both its frame and its
			// hit box are measured from the first of these.
			unsigned int TitleTextWidth();
			void DrawTitleText(unsigned int x, unsigned int y, bool hovered);

			// Places the bands against the current size, and draws them. Both
			// measure text, so both belong on the draw thread.
			void LayoutChrome();
			void DrawChrome();
			void DrawFooterRule();

			// Follows the mouse while the grip is held, and draws the grip.
			void DragResizeTo(unsigned int mouseX, unsigned int mouseY);
			void DrawResizeGrip();
			void DrawCloseButton();
		public:
			std::list<UITab*> Tabs;

			// The name is what the title bar reads; the config key is the section
			// of UI.ini the geometry is remembered under. They are told apart so a
			// window can be titled whatever suits it without its remembered
			// position being lost every time that title changes.
			//
			// A window made without a bar is drawn only while it is open, so
			// whoever owns it has to offer another way to it.
			UI(std::string name, std::string configKey, unsigned int xSize, unsigned int ySize,
				bool hasBar = true);
			UI(std::string name, unsigned int xSize, unsigned int ySize);
			~UI();

			void Lock() { EnterCriticalSection(&crit); };
			void Unlock() { LeaveCriticalSection(&crit); };

			unsigned int GetX() { return x; };
			unsigned int GetY() { return y; };
			unsigned int GetXSize() { return xSize; };
			unsigned int GetYSize() { return ySize; };
			unsigned int GetMinimizedX() { return minimizedX; };
			unsigned int GetMinimizedY() { return minimizedY; };

			// How wide the collapsed bar is. Measures text, so from the draw thread.
			unsigned int GetBarWidth() { return TitleTextWidth() + 8; };
			bool IsActive() { return active; };
			bool IsMinimized() { return minimized; };
			bool IsDragged() { return dragged; };
			bool IsVisible() { return visible; };
			std::string GetName() { return name; };
			const std::string& GetConfigKey() { return configKey; };
			unsigned int GetZOrder() { return zOrder; };

			void SetX(unsigned int newX);
			void SetY(unsigned int newY);
			void SetXSize(unsigned int newXSize);
			void SetYSize(unsigned int newYSize);
			void SetMinimizedX(unsigned int newX);
			void SetMinimizedY(unsigned int newY);
			void SetActive(bool newState) { Lock(); active = newState; Unlock(); };
			void SetMinimized(bool newState);
			void SetVisible(bool newState);
			void SetName(std::string newName) { Lock(); name = newName;  Unlock(); };

			// A note after the title, in grey so it reads as something about the
			// window rather than as part of its name. Drawn on the collapsed title
			// bar, where what it says - a version, for one - lands on a screenshot
			// of a window nobody thought to open first. An open window says it in
			// the footer instead.
			std::string GetSubtitle() { return subtitle; };
			void SetSubtitle(std::string text) { Lock(); subtitle = text; Unlock(); };
			void SetDragged(bool state, bool write_file); // only write config to file if write_file is true
			void SetDragged(bool state); // never writes the config file
			void SetZOrder(unsigned int newZ) { Lock(); zOrder = newZ; Unlock(); };

			// Makes the window a bar and nothing more: opening it calls this, and
			// the window is never shown.
			void SetOnBarOpened(std::function<void()> callback) { Lock(); onBarOpened = callback; minimized = true; Unlock(); };

			UITab* GetActiveTab() { if (!currentTab) { currentTab = (*Tabs.begin()); } return currentTab; };
			void SetCurrentTab(UITab* tab) { Lock(); currentTab = tab; Unlock(); };

			// The search band. Switched on once, by whoever owns the window; the
			// box belongs to the window so every panel searches through the same
			// control rather than building one of its own.
			void EnableSearch(std::string placeholder);
			bool HasSearch() { return searchBox != NULL; };

			// The group the bands are built into, for an owner putting its own
			// controls in the room it reserved. A hook in it is laid out against
			// the window's content box and is drawn and hidden with the window,
			// which is the whole reason not to hang one off the screen instead.
			HookGroup* GetChrome() { return (HookGroup*)chrome; };
			Inputhook* GetSearchBox() { return searchBox; };
			void SetSearchPlaceholder(std::string placeholder);
			unsigned int GetSearchBandHeight();

			// A square button on the end of the search row, for something that
			// belongs with the search rather than with any one panel. The search
			// box is narrowed to make room for it, and a button switched off
			// gives that room back.
			void EnableSearchButton(Icons::Kind icon, std::function<void()> onClick);
			Buttonhook* GetSearchButton() { return searchButton; };
			void SetSearchButtonShown(bool shown);
			void InvokeSearchButton();

			// Room kept clear under the search box, and where it starts. The
			// window holds the space and draws nothing in it; the owner lays its
			// own controls out against GetSearchExtraY().
			void SetSearchExtraHeight(unsigned int height);
			unsigned int GetSearchExtraHeight() { return searchExtraHeight; };
			unsigned int GetSearchExtraY();

			// The footer band, and what its button does: putting back what has
			// been changed in the window.
			void EnableFooter(std::function<void()> onRevert);
			bool HasFooter() { return footer != NULL; };

			// For a window whose changes wait to be saved: what its footer says
			// was changed is beside a mark that warns in place of the tick, and
			// its buttons are Discard, which is what putting back is called there,
			// and Save changes. After EnableFooter().
			void EnableFooterSave(std::function<void()> onSave);

			// For a window where something just made is backed out of or kept
			// before anything else is done with it, as a new rule in the Forge is:
			// the button that backs out, named by back, and then the one that keeps
			// it, named by keep. After EnableFooter().
			void EnableFooterInHand(std::string back, std::string keep,
				std::function<void()> onBack, std::function<void()> onKeep);

			// What is asked before the player puts the window away from the window
			// itself. One that answers false keeps the window, and closes it later
			// if it means to.
			void SetCloseGuard(std::function<bool()> guard) { Lock(); mayClose = guard; Unlock(); };

			// What the window has to say about itself, and after it what the panel
			// in front does, which is cut short where there is no room for it.
			void SetFooterNote(std::string text);
			void SetFooterStatus(std::string text);

			// Says that something was changed, beside its mark and the buttons
			// that act on it. Nothing said takes them all away.
			void SetFooterUpdated(std::string text);

			// Names what is in hand, beside its buttons, in place of what the
			// footer says was changed for as long as it is named. Nothing said
			// gives the end of the footer back. One that cannot be kept as it
			// stands, or cannot be backed out of, has that button greyed.
			void SetFooterInHand(std::string text, bool canKeep = true, bool canBack = true);

			unsigned int GetFooterBandHeight();

			// The tab row, which a window with one panel does not have: a single
			// tab labelled with the panel's name, under a title bar carrying the
			// window's, says the same thing twice and costs the panel a strip of
			// height to say it in.
			//
			// Unless the window says otherwise: one whose tabs are what it holds
			// rather than how it is divided up names its one tab, which the title
			// does not say.
			unsigned int GetTabBandHeight() {
				return (Tabs.size() > 1 || (loneTabShown && Tabs.size() == 1)) ? TAB_HEIGHT : 0;
			};
			void SetLoneTabShown(bool shown) { Lock(); loneTabShown = shown; Unlock(); };

			// Everything the window draws above and below its panels, which is
			// what a tab has to measure itself against.
			unsigned int GetChromeAboveHeight() { return TITLE_BAR_HEIGHT + GetTabBandHeight() + GetSearchBandHeight(); };
			unsigned int GetChromeBelowHeight() { return GetFooterBandHeight(); };

			// Which screen the window belongs to, and every hook built into it
			// with it. In a game unless the window says otherwise, which is what
			// every window but the login panel wants.
			HookVisibility GetVisibility() { return visibility; };
			void SetVisibility(HookVisibility screen) { Lock(); visibility = screen; Unlock(); };

			void OnDraw();
			static void Draw(HookVisibility screen);

			static void Sort(UI* zero);

			// Whether a window without focus is drawn see-through, so the game
			// shows behind it, rather than solid as the one with focus is.
			static void SetFadeWithoutFocus(bool fade) { fadeWithoutFocus = fade; };

			// Whether an open window in front of this one, on the same screen,
			// lies over the point.
			bool IsCoveredAt(unsigned int x, unsigned int y);

			// Whether the window is open on a screen and lies over the point.
			bool IsOpenAt(HookVisibility screen, unsigned int x, unsigned int y) {
				return visible && !minimized && visibility == screen && InWindow(x, y);
			};

			// Whether any window does. The mouse there is on that window, whether
			// or not anything in it has a use for what the mouse did.
			static bool At(HookVisibility screen, unsigned int x, unsigned int y);

			// Whether a window or an overlay does, so that the mouse there is on
			// nothing behind them: nothing of the game's, and nothing a module
			// draws on the screen.
			static bool HasMouse(HookVisibility screen, unsigned int x, unsigned int y);

			// Whether one lies over any of the rectangle, which need not be inside
			// this window: what it hangs outside itself can be over another.
			bool IsCoveredIn(unsigned int x, unsigned int y, unsigned int width,
				unsigned int height);

			bool OnLeftClick(bool up, unsigned int mouseX, unsigned int mouseY);
			static bool LeftClick(HookVisibility screen, bool up, unsigned int mouseX, unsigned int mouseY);

			bool OnRightClick(bool up, unsigned int mouseX, unsigned int mouseY);
			static bool RightClick(HookVisibility screen, bool up, unsigned int mouseX, unsigned int mouseY);

			// Whether the window can be resized by dragging its corner. Off by
			// default: a window whose contents are laid out to a fixed size would
			// be resized around them, so this is for windows whose tabs measure
			// themselves against the window.
			bool IsResizable() { return resizable; };
			void SetResizable(bool state) { Lock(); resizable = state; if (!state) resizing = false; Unlock(); };

			// True while the corner grip is held, in which case the window is
			// following the mouse and clicks belong to the grip.
			bool IsResizing() { return resizing; };
			void SetResizing(bool state, bool write_file);
			void SetResizing(bool state);

			// Smallest the window may be dragged to, clamped so a window can
			// always be got back to a usable size on a small screen. A window may
			// raise its own minimum, for contents needing more room than the
			// shared default leaves.
			void SetMinSize(unsigned int minX, unsigned int minY);

			// Pins the window to one size and takes away the grip. A size
			// remembered from UI.ini is overridden rather than honoured: a window
			// laid out to fit its contents has one right size, and a size left
			// over from when it could be dragged is not it.
			void SetFixedSize(unsigned int width, unsigned int height);
			unsigned int GetMinXSize();
			unsigned int GetMinYSize();

			bool InResizeGrip(unsigned int xPos, unsigned int yPos) {
				return resizable && !minimized &&
					xPos >= x + xSize - RESIZE_GRIP_SIZE && xPos <= x + xSize &&
					yPos >= y + ySize - RESIZE_GRIP_SIZE && yPos <= y + ySize;
			};

			// The button that puts the window away, at the end of its title bar.
			bool InCloseButton(unsigned int xPos, unsigned int yPos) {
				const unsigned int left = x + xSize - 1 - TITLE_BUTTON_INSET - TITLE_BUTTON_SIZE;
				const unsigned int top = y + (TITLE_BAR_HEIGHT - TITLE_BUTTON_SIZE) / 2;
				return !minimized && xPos >= left && xPos < left + TITLE_BUTTON_SIZE &&
					yPos >= top && yPos < top + TITLE_BUTTON_SIZE;
			};

			bool InWindow(unsigned int xPos, unsigned int yPos) { return xPos >= x && xPos <= x + xSize && yPos >= y && yPos <= y + ySize; };
			bool InTitle(unsigned int xPos, unsigned int yPos) { return xPos >= x && xPos <= x + xSize && yPos >= y && yPos <= y + TITLE_BAR_HEIGHT; };
			static bool InPos(unsigned int xPos, unsigned int yPos, unsigned int x, unsigned int y, unsigned int xSize, unsigned int ySize) { return xPos >= x && xPos <= x + xSize && yPos >= y && yPos <= y + ySize; };
	};
};
