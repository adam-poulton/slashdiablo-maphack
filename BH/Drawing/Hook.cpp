#include "Hook.h"
#include "Overlay.h"
#include "Atoms/Boxhook/Boxhook.h"
#include <algorithm>
#include "../D2Ptrs.h"
#include <cmath>

using namespace Drawing;
using namespace std;

// Where a press is said to have landed to a hook that something else covers at
// the place it really did: a point no hook reaches, and small enough to survive
// whatever arithmetic a hook does on it before finding that out.
#define PRESS_ELSEWHERE	0x3FFFFFFF

std::list<Hook*> Hook::Hooks;
std::vector<Hook::Event> Hook::events;
std::mutex Hook::eventLock;
Hook* Hook::pressedHook = NULL;
bool Hook::overlayGesture = false;
Hook* Hook::focus = NULL;
bool Hook::focusShown = false;

// How far outside a hook the mark that the keyboard is on it is drawn, and how
// thick.
#define FOCUS_MARK_OUTSET	Tokens::Space::XXS
#define FOCUS_MARK_WIDTH	1
int Hook::oogMouseX = 0;
int Hook::oogMouseY = 0;

/* Basic Hook Initializer
 *		Used for just drawing basic things on screen.
 */
Hook::Hook(HookVisibility visibility, unsigned int x, unsigned int y) : 
visibility(visibility), x(x), y(y), z(1), active(true), cut(false), enabled(true), alignment(None), group(NULL) {
	InitializeCriticalSection(&crit);
	Hooks.push_back(this);
}

/* Group Hook Initializer
 *		Used in conjuction with other basic hooks to create an advanced hook.
 */
Hook::Hook(HookGroup *group, unsigned int x, unsigned int y) :
visibility(Group), x(x), y(y), z(1), active(true), cut(false), enabled(true), alignment(None), group(group) {
	InitializeCriticalSection(&crit);
	Hooks.push_back(this);
	group->Hooks.push_back(this);
}

/* ~Hook()
 *	Takes the hook back out of everything holding a pointer to it. The dispatch
 *	list and the group both keep raw pointers, so a hook that is deleted without
 *	removing itself leaves them dangling.
 *
 *	Hooks are created and destroyed from the draw thread, which is also the only
 *	thread that walks these lists.
 */
Hook::~Hook() {
	//A hook can be deleted between the press and the release - relaying out a
	//panel throws its rows away - and the release must not reach the dead hook.
	if (pressedHook == this)
		pressedHook = NULL;
	if (focus == this)
		focus = NULL;
	//Nor may what it queued run once it is gone: a handler usually reaches back
	//into whatever owned the hook.
	{
		std::lock_guard<std::mutex> guard(eventLock);
		for (size_t i = events.size(); i-- > 0;)
			if (events[i].source == this)
				events.erase(events.begin() + i);
	}
	Hooks.remove(this);
	if (GetVisibility() == Group && group)
		group->Hooks.remove(this);
	DeleteCriticalSection(&crit);
}

/* Lock()
 *	Locks Critical Section so we can do work.
 */
void Hook::Lock() {
	EnterCriticalSection(&crit);
}

/* Unlock()
 *	Unlocks Critical Section so others can do work.
 */
void Hook::Unlock() {
	LeaveCriticalSection(&crit);
}

/* GetX()
 *	Returns the x screen position that the hook will drawn at.
 */
unsigned int Hook::GetX() {
	unsigned int retX = (GetVisibility() == Group) ? group->GetX() + x : x;

	//If needed, convert x to automap before continuing.
	if (visibility == Automap) {
		POINT ptPos;
		ScreenToAutomap(&ptPos, x,y);
		retX = ptPos.x;
	}

	if (alignment & Center) {
		//Determine the center of the group 
		if (GetVisibility() == Group)
			return group->GetX() + (group->GetXSize() / 2);
		//Center hook on the given x.
		return retX - (GetXSize() / 2);
	}

	if (alignment & Right) {
		// Flush with the group's right edge, less whatever inset the base x asks
		// for. An inset of zero, which is the usual case, is flush.
		if (GetVisibility() == Group)
			return (group->GetX() + group->GetXSize()) - GetXSize() - x;
		return retX - GetXSize();
	}
	return retX;
}

/* SetBaseX(unsigned int xPos)
 *	Sets the base x position, used for alignments 
 *  and/or offset from group position if necessary.
 */
void Hook::SetBaseX(unsigned int xPos) {
	Lock();
	x = xPos;
	Unlock();
}

/* GetBaseX()
 *	Returns the base x psotion, can be altered
 *	by alignment and groups if available.
 */
unsigned int Hook::GetBaseX() {
	return x;
}

/* GetY()
 *	Returns the x screen position that the hook will drawn at.
 */
unsigned int Hook::GetY() {
	unsigned int retY = (GetVisibility() == Group) ? group->GetY() + y : y;

	//If needed, convert x to automap before continuing.
	if (visibility == Automap) {
		POINT ptPos;
		ScreenToAutomap(&ptPos, x,y);
		retY = ptPos.y;
	}	
	
	if (alignment & Top)
		retY -= GetYSize();

	return retY;
}

/* SetBaseY(unsigned int yPos)
 *	Sets the base y position, used for alignments 
 *  and/or offset from group position if necessary.
 */
void Hook::SetBaseY(unsigned int yPos) {
	Lock();
	y = yPos;
	Unlock();
}

/* GetBaseY()
 *	Returns the base y position, can be altered
 *	by alignment and groups if available.
 */
unsigned int Hook::GetBaseY() {
	return y;
}

/* GetZOrder()
 *	Returns when the hook will be drawn compared 
 *	to other hooks.
 */
int Hook::GetZOrder() {
	return z;
}

/* SetZOrder(int zPos)
 *	Sets when the hook will be drawn compared to the other hooks.
 */
void Hook::SetZOrder(int zPos) {
	Lock();
	z = zPos;
	Unlock();
}

/* GetVisibility()
 *	Returns when the hook will be visible
 */
HookVisibility Hook::GetVisibility() {
	return visibility;
}

/* SetVisibility(HookVisibility newVisibility)
 *	Sets when the hook will be visible
 */
void Hook::SetVisibility(HookVisibility newVisibility) {
	Lock();
	visibility = newVisibility;
	Unlock();
}

/* IsActive()
 *	Returns if we are drawing the hook currently.
 */
bool Hook::IsActive() {
	// A grouped hook needs its group to be showing and to be shown itself, so
	// that a group can hide individual hooks. Hooks start active, so groups that
	// never touch this behave as they always have.
	return active && !cut && (!group || group->IsActive());
}

/* SetActive(bool newActive)
 *	Sets if we should be drawing the hook.
 */
void Hook::SetActive(bool newActive) {
	Lock();
	active = newActive;
	Unlock();
}

/* IsEnabled()
 *	Returns whether the hook answers input.
 */
bool Hook::IsEnabled() {
	return enabled && (!group || group->IsEnabled());
}

/* SetEnabled(bool newEnabled)
 *	Sets whether the hook answers input.
 */
void Hook::SetEnabled(bool newEnabled) {
	Lock();
	enabled = newEnabled;
	Unlock();
}

/* GetAlignment()
 *	Returns how we are going to align the hook
 */
int Hook::GetAlignment() {
	return alignment;
}

/* SetAlignment(int newAlign)
 *	Sets how we are to align the hook.
 */
void Hook::SetAlignment(int newAlign) {
	Lock();
	alignment = newAlign;
	Unlock();
}

/* GetGroup()
 *	Returns the hook's group.
 */
HookGroup* Hook::GetGroup() {
	return group;
}

/* SetGroup(HookGroup* newGroup)
 *	Sets the hook's group.
 */
void Hook::SetGroup(HookGroup* newGroup) {
	Lock();
	group = newGroup;
	Unlock();
}

/* SetOnClick(std::function<void()> handler)
 *	Sets what a click on the hook does.
 */
void Hook::SetOnClick(std::function<void()> handler) {
	Lock();
	clicked = handler;
	Unlock();
}

/* SetOnRightClick(std::function<void()> handler)
 *	Sets what a right click on the hook does.
 */
void Hook::SetOnRightClick(std::function<void()> handler) {
	Lock();
	rightClicked = handler;
	Unlock();
}

bool Hook::HasOnClick() {
	return (bool)clicked;
}

bool Hook::HasOnRightClick() {
	return (bool)rightClicked;
}

void Hook::Clicked() {
	if (clicked)
		Post(clicked);
}

void Hook::RightClicked() {
	if (rightClicked)
		Post(rightClicked);
}

void Hook::Post(std::function<void()> event) {
	std::lock_guard<std::mutex> guard(eventLock);
	events.push_back({ this, event });
}

/* DeliverEvents()
 *	Runs what the hooks have queued, oldest first. One at a time and under no
 *	lock, because what runs may queue more, or destroy a hook whose own event
 *	is still waiting, which takes that event back out.
 */
void Hook::DeliverEvents() {
	for (;;) {
		std::function<void()> run;
		{
			std::lock_guard<std::mutex> guard(eventLock);
			if (events.empty())
				return;
			run = events.front().run;
			events.erase(events.begin());
		}
		run();
	}
}

bool Hook::IsHovered() {
	if (pressedHook && pressedHook != this)
		return false;
	const int x = GetMouseX(), y = GetMouseY();
	if (x < 0 || y < 0)
		return false;
	return InRange((unsigned int)x, (unsigned int)y) &&
		!IsCoveredAt((unsigned int)x, (unsigned int)y);
}

bool Hook::IsPressed() {
	return pressedHook == this && IsHovered();
}

bool Hook::OnFocusKey(bool up, BYTE key) {
	if (key != VK_RETURN && key != VK_SPACE)
		return false;
	// A click on the hook's own corner, let go of: whatever the mouse does to
	// it, the key does.
	if (!up)
		OnLeftClick(true, GetX(), GetY());
	return true;
}

Hook* Hook::GetFocus() {
	if (!focus)
		return NULL;
	if (!focus->IsActive() || !focus->IsEnabled()) {
		SetFocus(NULL, false);
		return NULL;
	}
	// Left where it is while its window is not the one in front, so that it is
	// found again when the window is: a box keeps its caret meanwhile.
	HookGroup* window = focus->group ? focus->group->GetWindow() : NULL;
	return (window && !window->IsActive()) ? NULL : focus;
}

bool Hook::IsFocusMarked() {
	return focusShown && GetFocus() == this;
}

void Hook::SetFocus(Hook* hook, bool byKey) {
	focusShown = byKey;
	if (focus == hook)
		return;
	Hook* was = focus;
	focus = hook;
	if (was)
		was->OnFocusChanged(false);
	if (hook)
		hook->OnFocusChanged(true);
}

bool Hook::MoveFocus(HookGroup* window, int direction) {
	std::vector<Hook*> stops;
	for (HookIterator it = Hooks.begin(); it != Hooks.end(); ++it) {
		Hook* hook = *it;
		if (!hook->IsFocusable() || !hook->IsActive() || !hook->IsEnabled())
			continue;
		if ((hook->group ? hook->group->GetWindow() : NULL) == window)
			stops.push_back(hook);
	}
	if (stops.empty())
		return false;

	// Down the screen by where each hook's middle is, then gathered into rows:
	// a hook whose top is above the middle of the row's first is on that row,
	// however much taller or shorter than its neighbours it is. Each row is
	// then read left to right.
	std::stable_sort(stops.begin(), stops.end(), [](Hook* one, Hook* two) {
		return 2 * one->GetY() + one->GetYSize() < 2 * two->GetY() + two->GetYSize();
	});
	std::vector<Hook*> ordered;
	for (size_t from = 0; from < stops.size();) {
		const unsigned int middle = stops[from]->GetY() + stops[from]->GetYSize() / 2;
		size_t to = from + 1;
		while (to < stops.size() && stops[to]->GetY() <= middle)
			to++;
		std::stable_sort(stops.begin() + from, stops.begin() + to, [](Hook* one, Hook* two) {
			return one->GetX() < two->GetX();
		});
		ordered.insert(ordered.end(), stops.begin() + from, stops.begin() + to);
		from = to;
	}

	const int count = (int)ordered.size();
	const std::vector<Hook*>::iterator at = std::find(ordered.begin(), ordered.end(), GetFocus());
	int next = direction >= 0 ? 0 : count - 1;
	if (at != ordered.end())
		next = (((int)(at - ordered.begin()) + (direction >= 0 ? 1 : -1)) % count + count) % count;
	SetFocus(ordered[next], true);
	return true;
}

void Hook::DrawFocusMark(HookGroup* window) {
	Hook* hook = focusShown ? GetFocus() : NULL;
	if (!hook || hook->MarksOwnFocus() || (hook->group ? hook->group->GetWindow() : NULL) != window)
		return;
	const unsigned int out = FOCUS_MARK_OUTSET, edge = FOCUS_MARK_WIDTH;
	const unsigned int x = hook->GetX() > out ? hook->GetX() - out : 0;
	const unsigned int y = hook->GetY() > out ? hook->GetY() - out : 0;
	const unsigned int width = hook->GetXSize() + 2 * out, height = hook->GetYSize() + 2 * out;
	Boxhook::Draw(x, y, width, edge, Tokens::Fill::Accent, BTNormal);
	Boxhook::Draw(x, y + height - edge, width, edge, Tokens::Fill::Accent, BTNormal);
	Boxhook::Draw(x, y, edge, height, Tokens::Fill::Accent, BTNormal);
	Boxhook::Draw(x + width - edge, y, edge, height, Tokens::Fill::Accent, BTNormal);
}

/* InRange(unsigned int x, unsigned int y)
 *	Returns if the x/y are within the draw's area. The far edges are exclusive, so
 *	two hooks that sit against each other do not both answer for the pixel where
 *	they meet.
 */
bool Hook::IsCoveredAt(unsigned int x, unsigned int y) {
	if (group && group->IsCoveredAt(x, y))
		return true;
	return Overlays::Covers(this, x, y);
}

bool Hook::InRange(unsigned int x, unsigned int y) {
	return (IsActive() && IsEnabled() &&
		x >= GetX() &&
		y >= GetY() &&
		x < GetX() + GetXSize() &&
		y < GetY() + GetYSize());
}

// The size of the canvas the menus are drawn on: one of the two resolutions the
// game itself can be set to, whatever resolution a mod renders a game at.
// D2Gfx's mode is what names it, and unlike D2Client's resolution it answers on
// the menus. Mode 0 is 640x480; every other mode takes the 800x600 the menus
// have been drawn at since the game gained a second resolution.
static void GetMenuCanvas(unsigned int* width, unsigned int* height) {
	if (D2GFX_GetScreenSize() == 0) {
		*width = 640;
		*height = 480;
		return;
	}
	*width = 800;
	*height = 600;
}

/* Hook::GetScreenHeight()
 *	Returns the height of the canvas the current screen is drawn on.
 */
unsigned int Hook::GetScreenHeight() {
	if (D2CLIENT_GetPlayerUnit())
		return *p_D2CLIENT_ScreenSizeY;
	unsigned int width = 0, height = 0;
	GetMenuCanvas(&width, &height);
	return height;
}

/* Hook::GetScreenWidth()
 *	Returns the width of the canvas the current screen is drawn on.
 */
unsigned int Hook::GetScreenWidth() {
	if (D2CLIENT_GetPlayerUnit())
		return *p_D2CLIENT_ScreenSizeX;
	unsigned int width = 0, height = 0;
	GetMenuCanvas(&width, &height);
	return width;
}

int Hook::GetMouseX() {
	return D2CLIENT_GetPlayerUnit() ? (int)(*p_D2CLIENT_MouseX) : oogMouseX;
}

int Hook::GetMouseY() {
	return D2CLIENT_GetPlayerUnit() ? (int)(*p_D2CLIENT_MouseY) : oogMouseY;
}

// In a game the game's own position is moved, which is what pins the cursor to
// the point a window was grabbed by. Out of one there is nothing to move but
// what we keep ourselves.
void Hook::SetMousePosition(int x, int y) {
	if (D2CLIENT_GetPlayerUnit()) {
		*p_D2CLIENT_MouseX = x;
		*p_D2CLIENT_MouseY = y;
		return;
	}
	oogMouseX = x;
	oogMouseY = y;
}

/* Hook::ScreenToAutomap(POINT* ptPos, int x, int y)
 *	Writes the automap coordinates the given screen coordinates convert to.
 */
void Hook::ScreenToAutomap(POINT* ptPos, int x, int y) {
	x *= 32; y *= 32;
	ptPos->x = ((x - y)/2/(*(INT*)p_D2CLIENT_Divisor))-(*p_D2CLIENT_Offset).x+8; 
	ptPos->y = ((x + y)/4/(*(INT*)p_D2CLIENT_Divisor))-(*p_D2CLIENT_Offset).y-8; 
	if(D2CLIENT_GetAutomapSize()) { 
		--ptPos->x; 
		ptPos->y += 5; 
	}
}

/* Hook::ScreenToAutomapPrecise(POINT* ptPos, double x, double y)
 *	Writes the automap coordinates the given screen coordinates convert to,
 *	keeping the fraction of a subtile the position carries.
 */
void Hook::ScreenToAutomapPrecise(POINT* ptPos, double x, double y) {
	x *= 32; y *= 32;
	double divisor = (double)(*(INT*)p_D2CLIENT_Divisor);
	ptPos->x = (LONG)lround((x - y) / 2 / divisor) - (*p_D2CLIENT_Offset).x + 8;
	ptPos->y = (LONG)lround((x + y) / 4 / divisor) - (*p_D2CLIENT_Offset).y - 8;
	if (D2CLIENT_GetAutomapSize()) {
		--ptPos->x;
		ptPos->y += 5;
	}
}

/* Hook::AutomapToScreen(POINT* ptPos, int x, int y)
 *	Writes the screen coordinates the given automap coordinates convert to.
 */
void Hook::AutomapToScreen(POINT* ptPos, int x, int y) {
	ptPos->x = x; ptPos->y = y;
	D2COMMON_MapToAbsScreen(&ptPos->x, &ptPos->y);
}

/* ZSort
 *	Compares hook Z Orders
 */
bool ZSort (Hook* one, Hook* two) {
	return one->GetZOrder() < two->GetZOrder();
}

/* Hook::Draw(HookVisibility type)
 *	Called by Handlers to draw appropirate hooks
 */
void Hook::Draw(HookVisibility type) {
	if (type != Drawing::OutOfGame) {
		// The Z order of the hooks doesn't get changed while OOG, so there's
		// no need to repeatedly sort them. In a game it seldom does between one
		// frame and the next, and looking costs far less than sorting.
		if (!std::is_sorted(Hooks.begin(), Hooks.end(), ZSort))
			Hooks.sort(ZSort);
	}
	for (HookIterator it = Hooks.begin(); it!=Hooks.end(); ++it)
		if ((*it)->GetVisibility() == type || (*it)->GetVisibility() == Perm)
			(*it)->OnDraw();
	DrawFocusMark(NULL);
}

/* Hook::LeftClick(bool up, unsigned int x, unsigned int y)
 *	Offers the press to the hooks, remembers which one took it, and gives that
 *	same hook the release. A click activates a control only when both ends of the
 *	gesture landed on it: releasing anywhere else cancels.
 */
// Which screen the hook is really on. A hook in a group has no screen of its
// own: the group it was built into is what is shown or hidden, so the group
// answers for it. A group with nothing owning it answers for itself.
HookVisibility Hook::GetScreen() {
	if (visibility == Group && group)
		return group->GetVisibility();
	return visibility;
}

bool Hook::AnswersOn(HookVisibility screen) {
	HookVisibility mine = GetScreen();
	// Drawn on every screen, so answering on every screen.
	if (mine == Perm)
		return true;
	// The automap is only ever drawn inside a game.
	if (mine == Automap)
		return screen == InGame;
	return mine == screen;
}

bool Hook::LeftClick(HookVisibility screen, bool up, unsigned int x, unsigned int y) {
	Hooks.sort(ZSort);
	Overlay* top = Overlays::Top(screen);
	if (top && top->OverlayIsModal()) {
		// What takes the whole screen takes the whole gesture, wherever it lands,
		// so there is nothing to pair.
		pressedHook = NULL;
		overlayGesture = true;
		top->OverlayHook()->OnLeftClick(up, x, y);
		return true;
	}

	// A release is on whatever its press was on.
	if (up) {
		Hook* pressed = pressedHook;
		pressedHook = NULL;
		if (!pressed)
			return false;
		// Switched off or hidden while the button was held: no longer answering
		// input, so it doesn't act on the release either.
		if (pressed->IsActive() && pressed->IsEnabled())
			pressed->OnLeftClick(true, x, y);
		// The game never saw the press, so it must not see the release, whether
		// or not the release came back down on the hook that took the press.
		return true;
	}

	pressedHook = NULL;
	overlayGesture = false;
	bool block = false;
	// The overlay in front hangs over the hooks laid out below it, and has to be
	// offered the press ahead of them for the same reason it is drawn over them.
	// A press it takes is on it, so none of what it covers hears it: a slider or
	// a list under it acts on the press itself.
	Hook* front = top ? top->OverlayHook() : NULL;
	if (front && front->OnLeftClick(false, x, y)) {
		pressedHook = front;
		overlayGesture = true;
		return true;
	}
	// A press it did not take landed somewhere else, which sends it away.
	if (top && Overlays::IsOpen(top))
		top->DismissOverlay();
	// Every hook hears the press - it is how an input box loses the caret - but
	// only the first to claim it holds the gesture.
	for (HookIterator it = Hooks.begin(); it != Hooks.end(); ++it) {
		if ((*it) == front || !(*it)->IsActive() || !(*it)->IsEnabled())
			continue;
		if (!(*it)->AnswersOn(screen))
			continue;
		// A hook under another window or an overlay still hears that there was
		// a press, so its box gives up the caret, but hears it as one that
		// landed nowhere near it and cannot claim it.
		if ((*it)->IsCoveredAt(x, y)) {
			(*it)->OnLeftClick(false, PRESS_ELSEWHERE, PRESS_ELSEWHERE);
			continue;
		}
		if ((*it)->OnLeftClick(false, x, y)) {
			if (!pressedHook)
				pressedHook = *it;
			block = true;
		}
	}
	// The keyboard goes where the press went, or nowhere.
	SetFocus(pressedHook && pressedHook->IsFocusable() ? pressedHook : NULL, false);
	return block;
}

/* Hook::RightClick(bool up, unsigned int x, unsigned int y)
 *	Calls the Right Click handlers and blocks click if needed.
 */
bool Hook::RightClick(HookVisibility screen, bool up, unsigned int x, unsigned int y) {
	Hooks.sort(ZSort);
	bool block = false;
	Overlay* top = Overlays::Top(screen);
	if (top && top->OverlayIsModal()) {
		top->OverlayHook()->OnRightClick(up, x, y);
		return true;
	}
	// A press off the overlay in front sends it away, with either button.
	if (top && !up && !top->OverlayContains(x, y))
		top->DismissOverlay();
	for (HookIterator it = Hooks.begin(); it!=Hooks.end(); ++it)
		if ((*it)->IsActive() && (*it)->IsEnabled() && (*it)->AnswersOn(screen) &&
				!(*it)->IsCoveredAt(x, y))
			if ((*it)->OnRightClick(up, x, y))
				block = true;
	return block;
}

/* Hook::MouseWheel(int notches, unsigned int x, unsigned int y)
 *	Offers the wheel to the hooks, front to back. Unlike a click, only one hook
 *	acts on it: scrolling two things at once with one gesture is never wanted.
 */
bool Hook::MouseWheel(HookVisibility screen, int notches, unsigned int x, unsigned int y) {
	Hooks.sort(ZSort);
	// The overlay in front is over whatever scrolls behind it, so it hears the
	// wheel first, as it does a click, and one that takes the whole screen
	// leaves the wheel to nothing else.
	Overlay* top = Overlays::Top(screen);
	if (top && (top->OverlayHook()->OnMouseWheel(notches, x, y) || top->OverlayIsModal()))
		return true;
	Hook* front = top ? top->OverlayHook() : NULL;
	for (HookIterator it = Hooks.begin(); it!=Hooks.end(); ++it)
		if ((*it) != front && (*it)->IsActive() && (*it)->IsEnabled() && (*it)->AnswersOn(screen) &&
				!(*it)->IsCoveredAt(x, y))
			if ((*it)->OnMouseWheel(notches, x, y))
				return true;
	return false;
}

/* Hook::KeyClick(bool bUp, BYTE bKey, LPARAM lParam)
 *	Calls the Key Click handlers and blocks click if needed.
 */
bool Hook::KeyClick(HookVisibility screen, bool bUp, BYTE bKey, LPARAM lParam) {
	Hooks.sort(ZSort);
	bool block = false;
	// Escape sends away whatever is up for the moment and is heard by nothing
	// else, so one press undoes one thing. Taken on the release, and the press
	// swallowed with it, so the window it was opened from doesn't close on the
	// same key.
	Overlay* top = Overlays::Top(screen);
	if (top && bKey == VK_ESCAPE) {
		if (bUp)
			top->DismissOverlay();
		return true;
	}
	// The overlay in front hears a key before anything under it, and one that
	// takes the whole screen leaves the key to nothing else of ours. A release
	// it has no use for still reaches the game, which may have seen the press.
	if (top) {
		const bool taken = top->OverlayHook()->OnKey(bUp, bKey, lParam);
		if (taken || top->OverlayIsModal())
			return taken || !bUp;
	}
	// The hook the keyboard was put on with a key hears the key before anything
	// else of ours, and what it takes nothing else hears.
	Hook* focused = focusShown ? GetFocus() : NULL;
	if (focused && focused->AnswersOn(screen) && focused->OnFocusKey(bUp, bKey))
		return true;
	for (HookIterator it = Hooks.begin(); it!=Hooks.end(); ++it)
		if ((*it)->IsActive() && (*it)->IsEnabled() && (*it)->AnswersOn(screen))
			if ((*it)->OnKey(bUp, bKey, lParam))
				block = true;
	return block;
}
