#pragma once
#include <functional>
#include <list>
#include <mutex>
#include <vector>
#include <Windows.h>
#include <string>
#include "Tokens/Tokens.h"

namespace Drawing {
	// HookGroups allow use of the basic hooks(Line,Text,Box,Frame)
	//	in more advanced hooks(Input,UI,Button) that require
	//	multiple basic hooks.
	enum HookVisibility {InGame,OutOfGame,Automap,Perm,Group};

	class Hook;
	class HookGroup {
		public:
			std::list<Hook*> Hooks;
			virtual unsigned int GetX() = 0;
			virtual unsigned int GetY() = 0;
			virtual unsigned int GetXSize() = 0;
			virtual unsigned int GetYSize() = 0;
			virtual bool IsActive() = 0;

			// Whether what is in the group answers input. A group inside a hook asks
			// that hook, so switching off a container switches off all it holds.
			virtual bool IsEnabled() { return true; };

			// Which screen the group is on, which is the screen every hook in it
			// is on: a hook in a group carries Group rather than a screen of its
			// own, so this is the only thing that can answer for it.
			virtual HookVisibility GetVisibility() = 0;

			// Whether something drawn in front of the group hides this point of
			// it. A hook there does not hear the mouse: a window lying under
			// another is not what a click on the one over it was aimed at. A
			// group inside a hook asks that hook, and one that nothing is ever
			// drawn in front of has nothing to say.
			virtual bool IsCoveredAt(unsigned int x, unsigned int y) { return false; };

			// The window the group is part of: itself where it is one, and NULL for
			// a group inside a hook that hangs off the screen rather than off a
			// window. What is drawn over a window is drawn after that window, and
			// this is how it is known which one that is.
			virtual HookGroup* GetWindow() { return this; };
	};

	enum BoxTrans {BTThreeFourths, BTOneHalf, BTOneFourth, BTWhite, BTBlack, BTNormal, BTScreen, BTHighlight, BTFull};
	enum {None=0, Center=1, Right=2, Top=4};


	typedef std::list<Hook*> HookList;
	typedef std::list<Hook*>::iterator HookIterator;

	class Hook {
		private:
			static HookList Hooks;//Holds a list of every basic hook used.

			//The hook that took the left button down, until it comes back up. A
			//click belongs to one control for the length of the gesture, so the
			//capture is held here rather than in each hook: it is a property of
			//the gesture and not of any one control.
			static Hook* pressedHook;

			//Whether the gesture in hand is on something drawn over everything
			//else: the open colour picker, or an open dropdown's list.
			static bool overlayGesture;

			//The hook the keyboard is on, and whether a key put it there. A click
			//moves it too, so that Tab carries on from what was last clicked, but
			//only a key marks it: someone using the mouse is shown nothing new, and
			//Enter does not act on a control they merely clicked a while ago.
			static Hook* focus;
			static bool focusShown;

			// The cursor, as the window procedure last reported it. Only read
			// outside a game, where nothing else keeps it.
			static int oogMouseX;
			static int oogMouseY;
			HookVisibility visibility;//When we should show the hook.
			unsigned int x, y, z;//Hooks screen coordinates and the z-order.
			CRITICAL_SECTION crit;//Critical Section so we don't have race conditions.
			bool active;//Boolean to hold if we should draw the hook or not.

			//Whether the hook is past what is shown of the container that lays it
			//out. Apart from active, which is its owner's: a hook that is cut off
			//still takes its place in the layout.
			bool cut;

			//Whether the hook will answer input. Separate from active, which is
			//whether it is drawn at all
			bool enabled;
			int alignment;//Holds what type of alignment(if any) we should use.
			HookGroup* group;//Holds the group this hook is associated with.
			//What to do once the hook has been clicked, with either button.
			std::function<void()> clicked, rightClicked;

			//What the hooks have asked to have done, and which of them asked. Run by
			//DeliverEvents() rather than where the click was seen, so that what a
			//click sets off never runs inside the dispatch of the click itself, where
			//it could destroy the hooks still being walked.
			struct Event {
				Hook* source;
				std::function<void()> run;
			};
			static std::vector<Event> events;
			static std::mutex eventLock;
		protected:
			//Says the hook was clicked: the button went down on it and came back up
			//on it. Queues whatever SetOnClick() asked for, and nothing where
			//nothing was asked.
			void Clicked();
			void RightClicked();

			//Queues something of the hook's own to be done when events are next
			//delivered. Dropped if the hook is destroyed before then.
			void Post(std::function<void()> event);
		public:
			//Two Hook Initializations; one for basic hooks, one for grouped hooks.
			Hook(HookVisibility visibility, unsigned int x, unsigned int y);
			Hook(HookGroup* group, unsigned int x, unsigned int y);
			//Unregisters the hook from the dispatch list and from its group, so a
			//hook can be destroyed while the game is running.
			virtual ~Hook();

			//Critical Section Helpers.
			void Lock();
			void Unlock();

			//Returns the x position of where the hook will be drawn.
			unsigned int GetX();

			//Returns the base x position not calculating in groups or alignment.
			unsigned int GetBaseX();

			//Sets the base x position, or offset from groups x position.
			void SetBaseX(unsigned int xPos);

			//Returns the width of the hook, determine by super-class.
			virtual unsigned int GetXSize() = 0;


			//Returns the y position of where the hook will be drawn.
			unsigned int GetY();

			//Returns the base y position not calculating in groups or alignment.
			unsigned int GetBaseY();

			//Sets the base y position, or offset from groups y position.
			void SetBaseY(unsigned int yPos);

			//Returns the height of the hook, determine by super-class.
			virtual unsigned int GetYSize() = 0;


			//The size the hook would be drawn at left to itself, which is where
			//whatever lays it out starts from. The size it is at now, unless it is
			//a hook drawn at whatever size it is given: that one has to say what it
			//would like, its size now being only what it was last given.
			virtual unsigned int GetNaturalXSize() { return GetXSize(); };
			virtual unsigned int GetNaturalYSize() { return GetYSize(); };

			//The least it can be drawn at.
			virtual unsigned int GetMinXSize() { return GetNaturalXSize(); };
			virtual unsigned int GetMinYSize() { return GetNaturalYSize(); };

			//How tall it would be at a width, for a hook whose height follows the
			//width it is given, as a row that wraps does.
			virtual unsigned int GetHeightFor(unsigned int width) { return GetNaturalYSize(); };

			//Told the room it has been given by whatever lays it out. A hook drawn
			//at a size of its own takes no notice.
			virtual void Resize(unsigned int width, unsigned int height) {};

			//Places whatever the hook lays out, now rather than as it is next
			//drawn, for whoever has to read where things went this frame. A hook
			//that lays nothing out has nothing to do.
			virtual void LayOut() {};

			//Shows only what is whole of the hook within so many pixels of its top,
			//for a container that shows part of what it lays out. All of it or none,
			//for a hook that is not made of rows.
			virtual void ShowTo(int height) { SetCut((int)GetYSize() > height); };
			void SetCut(bool isCut) { Lock(); cut = isCut; Unlock(); };


			//Returns when the hook will be drawn compared to other hooks.
			int GetZOrder();

			//Sets when the hook will be drawn compared to the other hooks.
			void SetZOrder(int zPos);


			//Returns when the hook will be visible
			HookVisibility GetVisibility();

			// Which screen the hook is really on: its own, or its group's where it
			// is in one. A hook built into a group carries Group and nothing that
			// names a screen, so this is what has to be asked instead.
			HookVisibility GetScreen();

			// Whether the hook answers input that arrived on that screen. A hook
			// that is drawn everywhere answers everywhere.
			bool AnswersOn(HookVisibility screen);

			//Sets when the hook will be visible
			void SetVisibility(HookVisibility newVisibility);


			//Returns if we are drawing the hook currently.
			bool IsActive();

			//Sets if we should be drawing the hook.
			void SetActive(bool newActive);

			//Returns whether the hook is itself set to be drawn, whatever the group
			//it is in is doing.
			bool IsShown() { return active; };


			//Returns whether the hook answers input, which it does not where the
			//group it is in does not. A disabled hook is still drawn, and draws
			//itself dimmed to say so.
			bool IsEnabled();

			//Sets whether the hook answers input.
			void SetEnabled(bool newEnabled);


			//Returns how we are going to align the hook.
			int GetAlignment();

			//Sets how we are to align the hook.
			void SetAlignment(int newAlign);

			
			//Returns the hook's group.
			HookGroup* GetGroup();

			//Sets the hook's group.
			void SetGroup(HookGroup* newGroup);

			//What to do when the hook is clicked: pressed and let go of while still
			//on it. Run once for each click, when events are next delivered, which
			//is on the game's own thread and outside the handling of the click.
			void SetOnClick(std::function<void()> handler);
			void SetOnRightClick(std::function<void()> handler);
			bool HasOnClick();
			bool HasOnRightClick();

			//Runs what the hooks have queued. Called once a frame from the game's
			//loop, and from the menus' draw where there is no loop.
			static void DeliverEvents();

			//Whether the mouse is on the hook and a click there would be the
			//hook's: it is drawn, answering input, not covered at that point by
			//anything in front of it, and no other hook is holding the button.
			bool IsHovered();

			//Whether Tab stops on the hook.
			virtual bool IsFocusable() { return false; };

			//Whether the hook says for itself that the keyboard is on it, as a text
			//box does with its caret, so that no mark is drawn round it.
			virtual bool MarksOwnFocus() { return false; };

			//Told that the keyboard has come to the hook, or left it.
			virtual void OnFocusChanged(bool focused) {};

			//A key pressed while the keyboard is on the hook and marked there.
			//Return true to take it. Enter and the space bar click the hook unless
			//it says otherwise.
			virtual bool OnFocusKey(bool up, BYTE key);

			bool HasFocus() { return focus == this; };

			//Whether the keyboard is on the hook and a key put it there, which is
			//when a hook that marks itself draws its mark.
			bool IsFocusMarked();

			//The hook the keyboard is on, or NULL: none, or one that has since been
			//hidden or switched off, or whose window is not the one in front.
			static Hook* GetFocus();
			static void SetFocus(Hook* hook, bool byKey);

			//Moves the keyboard to the next hook of a window that takes it, or the
			//one before, in reading order: down the rows, and along each. Wraps at
			//either end. False where the window has nothing to stop on.
			static bool MoveFocus(HookGroup* window, int direction);

			//Draws the mark round the hook the keyboard is on, where a key put it
			//there and it is part of this window. NULL is for a hook in none.
			static void DrawFocusMark(HookGroup* window);

			//Whether the left button is held on the hook, having gone down on it,
			//with the mouse still on it: letting go now would click it.
			bool IsPressed();

			//Determine if the given x/y set is within the hooks drawing area.
			bool InRange(unsigned int x, unsigned int y);

			// Whether something drawn in front of the hook hides this point: a
			// window over its group, or a floating list hanging over it.
			bool IsCoveredAt(unsigned int x, unsigned int y);


			// How far below the hook's top its text is drawn.
			// Only the hook knows where its own text goes.
			virtual unsigned int GetTextInset() { return 0; };

			//This is the function in super-class we actually draw the function.
			virtual void OnDraw() = 0;

			//Function gets called when someone clicks, return true to block the click.
			virtual bool OnLeftClick(bool up, unsigned int x, unsigned int y) { return false; };
			virtual bool OnRightClick(bool up, unsigned int x, unsigned int y) { return false; };

			//Function gets called when someone types, return true to block the input.
			virtual bool OnKey(bool up, BYTE key, LPARAM lParam) { return false; };

			//Function gets called when the mouse wheel turns, return true to block it.
			//notches is signed: positive is a turn away from the user, ie scroll up.
			virtual bool OnMouseWheel(int notches, unsigned int x, unsigned int y) { return false; };


			//Static function to draw all the hooks with the given visibility.
			static void Draw(HookVisibility type);

			//Static function to check if we interacted with any hooks.
			// Every dispatcher is told which screen the input arrived on and
			// offers it only to the hooks that are on that screen. Without it a
			// hook laid out for a game answers a click on the login screen, where
			// it is not drawn and cannot be seen.
			static bool LeftClick(HookVisibility screen, bool up, unsigned int x, unsigned int y);
			static bool RightClick(HookVisibility screen, bool up, unsigned int x, unsigned int y);
			static bool KeyClick(HookVisibility screen, bool bUp, BYTE bKey, LPARAM lParam);
			static bool MouseWheel(HookVisibility screen, int notches, unsigned int x, unsigned int y);

			// Whether the left click LeftClick() was just given, press or release,
			// went to the open colour picker or an open dropdown's list. Those are
			// drawn over everything else, so nothing else is to hear that click:
			// not a window under them, and not the game.
			static bool ClickOnOverlay() { return overlayGesture; };

			// The canvas the current screen is drawn on, which is what a
			// position or a size is clamped against.
			//
			// In a game that is the game's resolution. Out of one it is the
			// menus', which is not the same number: D2Client's resolution
			// describes a loaded game, so before the first game it still holds
			// the game's smallest and after one it holds whatever that game
			// rendered at, which a resolution mod makes larger than the menus
			// ever are.
			static unsigned int GetScreenHeight();
			static unsigned int GetScreenWidth();

			// Where the cursor is, in the coordinates everything here is drawn
			// and hit tested in.
			//
			// In a game that is the game's own position, which the drag code
			// writes to as well as reads. Out of a game D2Client is not running
			// its input loop and never updates it, so the position is tracked
			// from the window's own mouse messages instead. Asking here rather
			// than reading the game's variable is what lets one control work on
			// both screens.
			static int GetMouseX();
			static int GetMouseY();
			static void SetMousePosition(int x, int y);
			static void ScreenToAutomap(POINT* ptPos, int x, int y);

			// The same projection for a position that falls between subtiles.
			// A subtile is worth several automap pixels, so a shape worked out
			// in world space keeps its curve here instead of stepping from one
			// subtile to the next.
			static void ScreenToAutomapPrecise(POINT* ptPos, double x, double y);
			static void AutomapToScreen(POINT* ptPos, int x, int y);

	};
};