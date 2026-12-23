#include "D2Ptrs.h"
#include "BH.h"
#include "D2Stubs.h"
#include "Constants.h"
#include "D2Version.h"
#include "ItemSkills.h"
#include "Drawing/Atoms/ItemImage/ItemImage.h"
#include "Drawing/Atoms/UnitSprite/MonsterSprite.h"
#include "Modules/AgentDriver/AgentDriver.h"
#include "Modules/ChatLink/ChatLink.h"

#include <iterator>

// Whether a press of the left button that was on a window is still held, as it
// is while the window is dragged or a list in it scrolled by its bar. The mouse
// is the window's until then, wherever it goes.
static bool leftHeldOnWindow = false;

// Whether the cursor is on something of ours, and so on nothing of the game's.
static bool CursorOnWindow() {
	const DWORD x = *p_D2CLIENT_MouseX, y = *p_D2CLIENT_MouseY;
	return leftHeldOnWindow || Drawing::UI::HasMouse(Drawing::InGame, x, y) ||
		Drawing::StatsDisplay::At(x, y);
}

// Below any screen. The game finds what is under the cursor by both its
// coordinates, so moving one is enough, and x still says which half of the
// screen the cursor is on.
#define CURSOR_AWAY_Y 0x4000

static bool cursorHidden = false;
static DWORD hiddenCursorY = 0;

static void HideCursorFromGame() {
	if (cursorHidden || !CursorOnWindow())
		return;
	hiddenCursorY = *p_D2CLIENT_MouseY;
	*p_D2CLIENT_MouseY = CURSOR_AWAY_Y;
	cursorHidden = true;
}

static void ReturnCursorToGame() {
	if (!cursorHidden)
		return;
	*p_D2CLIENT_MouseY = hiddenCursorY;
	cursorHidden = false;
}

void __stdcall SelectUnitUnderCursor() {
	HideCursorFromGame();
	D2CLIENT_SelectUnitUnderCursor();
	ReturnCursorToGame();
}

void __stdcall DrawGameUI(void* view) {
	HideCursorFromGame();
	D2CLIENT_DrawUI(view);
	ReturnCursorToGame();
}

void GameDraw() {
	// The game calls this from inside DrawUI. A window being dragged moves the
	// cursor as it is drawn, so it is returned here and not only after.
	ReturnCursorToGame();
	__raise BH::moduleManager->OnDraw();
	Drawing::UI::Draw(Drawing::InGame);
	Drawing::StatsDisplay::Draw();
	Drawing::Hook::Draw(Drawing::InGame);
	Drawing::Overlays::DrawFront(Drawing::InGame);
#ifdef BH_AGENT
	AgentDriver::FrameEnd(true);
#endif
}

void GameAutomapDraw() {
	__raise BH::moduleManager->OnAutomapDraw();
}

void OOGDraw() {
	Drawing::ItemImage::ForgetAllTextures();
	Drawing::MonsterSprite::ForgetAllTextures();
	// The menus run no loop of the game's, so what the controls queued is run here.
	Drawing::Hook::DeliverEvents();
	Drawing::Hook::Draw(Drawing::OutOfGame);
	// The modules before the windows, as GameDraw() does it. A window is drawn
	// from whatever its panels last laid out, so a panel that has not been given
	// its frame yet is one drawn before it has any columns, any rows or any size.
	__raise BH::moduleManager->OnOOGDraw();
	Drawing::UI::Draw(Drawing::OutOfGame);
	Drawing::Overlays::DrawFront(Drawing::OutOfGame);
#ifdef BH_AGENT
	AgentDriver::FrameEnd(false);
#endif
}
 
void GameLoop() {
	Drawing::Hook::DeliverEvents();
	// A panel's hovered item is found as the mouse moves, not as the panel is
	// drawn, and is kept until the next move.
	if (CursorOnWindow())
		D2CLIENT_ForgetHoveredItem();
	__raise BH::moduleManager->OnLoop();
}

// Where D2Net 1.13c keeps the pointer to its connection context and the lock that
// guards it, the load the guard stands in for, and where the receive thread goes
// when it finds the connection closed. Reached by offset because only
// netContextGuard knows they are there, and only on the version it is installed
// on.
#define NET_CONTEXT_113C	0xB244
#define NET_LOCK_113C		0xB400
#define NET_GUARD_113C		0x7363
#define NET_THREAD_CLOSE_113C	0x74A5

static DWORD** netContext;
static CRITICAL_SECTION* netLock;
static DWORD netResume;
static DWORD netThreadClose;

// Config::ReadBoolean keeps the address it is given and Config::Write reads
// through it on every game exit, so what it is given has to outlive the call.
static bool netGuardEnabled = true;

void NetContextGuard_Interception();

// D2Net's receive thread reads its connection context while holding the lock that
// guards it, but tests whether the connection is still open before taking that
// lock. A close landing between the two frees the context and nulls the pointer,
// and the thread faults reading through it. The shorter the client's wait on a
// join that is going nowhere, the likelier the close is to land there, because
// the socket is still carrying the join when it is torn down.
//
// Stands in for the first read of the context, where the lock is already held and
// so no close can be in progress. That one read answers for the whole run: every
// later read of the pointer is under the same lock, and only a close nulls it.
Patch* netContextGuard = new Patch(Jump, D2NET, { NET_GUARD_113C, 0 },
	(int)NetContextGuard_Interception, 5);

// Non-zero to send the thread to its close, having given the lock up on the way
// out as every other path off that run does.
DWORD NetContextGone() {
	if (*netContext)
		return 0;

	LeaveCriticalSection(netLock);
	return 1;
}

void __declspec(naked) NetContextGuard_Interception()
{
	/*
	Decides whether the context the run is about to read is still there. Only eax,
	ecx and edx are dead at the load this replaces, and a call leaves the rest as
	the client had them.
	*/
	__asm
	{
		CALL NetContextGone
		TEST EAX, EAX
		JNZ closed

		; Original code
		CMP DWORD PTR [ESP+0x10], ESI
		PUSH ESI
		MOV ECX, netResume
		JMP ECX

	closed:
		MOV ECX, netThreadClose
		JMP ECX
	}
}

// Installed once and never removed. The thread it guards runs for as long as a
// connection is open, and rewriting the bytes that thread is executing is the
// kind of race the guard is there to close.
void InstallNetContextGuard() {
	// Only 1.13c's D2Net has been read for these.
	if (D2Version::GetGameVersionID() != VERSION_113c)
		return;

	// Read from the file and not offered in the settings window: it is here to
	// answer whether the guard is behind a problem, not as something to choose,
	// and it takes effect at load rather than when a setting changes.
	BH::config->ReadBoolean("Net Context Guard", netGuardEnabled);
	if (!netGuardEnabled)
		return;

	netContext = (DWORD**)Patch::GetDllOffset(D2NET, NET_CONTEXT_113C);
	netLock = (CRITICAL_SECTION*)Patch::GetDllOffset(D2NET, NET_LOCK_113C);
	netResume = Patch::GetDllOffset(D2NET, NET_GUARD_113C + 5);
	netThreadClose = Patch::GetDllOffset(D2NET, NET_THREAD_CLOSE_113C);

	netContextGuard->Install();
}

DWORD WINAPI GameThread(VOID* lpvoid) {
	bool inGame = false;
	while(true) {
		if ((*p_D2WIN_FirstControl) && inGame) {
			inGame = false;
			__raise BH::moduleManager->OnGameExit();
			BH::config->Write();
			BH::oogDraw->Install();
		} else if (D2CLIENT_GetPlayerUnit() && !inGame) {
			inGame = true;
			__raise BH::moduleManager->OnGameJoin();
			BH::oogDraw->Remove();
		}
		Sleep(10);
	}
}

// Whether the character that follows the last key belongs to one of our controls.
//
// Blocking a keydown is not enough to keep the key out of the game. The menus'
// own boxes are typed into by WM_CHAR, and TranslateMessage posts that character
// from the keydown before the keydown is ever dispatched, so the character is
// already on its way when we decide to swallow the key it came from. A key one of
// our controls took has to take its character with it.
static bool charBelongsToHook = false;

// Whether the last press of each button was kept from the game. The game goes on
// walking or using a skill until it sees the button come up, so it has to see the
// release of every press it saw, wherever the mouse has got to by then, and has
// no use for the release of one it did not.
static bool leftPressKept = false;
static bool rightPressKept = false;

// Whether the last press of the left button was on a window, or on something
// hanging over one, and so is let go of there.
static bool leftPressOnWindow = false;

// Offers a press of the left button to everything of ours, and says whether it is
// kept from the game. One on a window, or on a list or a menu hanging over the
// screen, is on nothing behind it: not the game, and not a module that acts on
// the item lying there.
static bool LeftPress(Drawing::HookVisibility screen, int mouseX, int mouseY) {
	// Asked first, since the press can be what sends the overlay away.
	const bool onOverlay = Drawing::Overlays::At(screen, mouseX, mouseY);
	bool block = Drawing::Hook::LeftClick(screen, false, mouseX, mouseY);
	leftPressOnWindow = false;
	// An open colour picker's or dropdown list's alone: not even the window it
	// belongs to hears it.
	if (Drawing::Hook::ClickOnOverlay())
		return true;
	leftPressOnWindow = Drawing::UI::LeftClick(screen, false, mouseX, mouseY) || onOverlay;
	if (leftPressOnWindow)
		return true;
	if (screen == Drawing::InGame && Drawing::StatsDisplay::Click(false, mouseX, mouseY))
		block = true;
	__raise BH::moduleManager->OnLeftClick(false, mouseX, mouseY, &block);
	return block;
}

// Gives the release to whatever heard the press, wherever the mouse is by now: a
// window being dragged, or a module whose button is held down.
static void LeftRelease(Drawing::HookVisibility screen, int mouseX, int mouseY) {
	Drawing::Hook::LeftClick(screen, true, mouseX, mouseY);
	if (Drawing::Hook::ClickOnOverlay())
		return;
	if (leftPressOnWindow) {
		Drawing::UI::LeftClick(screen, true, mouseX, mouseY);
		return;
	}
	if (screen == Drawing::InGame)
		Drawing::StatsDisplay::Click(true, mouseX, mouseY);
	// The press has already settled whether the game sees the release.
	bool block = leftPressKept;
	__raise BH::moduleManager->OnLeftClick(true, mouseX, mouseY, &block);
}

// Offers a press or a release of the right button to everything of ours, and
// says whether it is kept from the game, as LeftPress() does.
static bool RightClick(Drawing::HookVisibility screen, bool up, int mouseX, int mouseY) {
	const bool onOverlay = Drawing::Overlays::At(screen, mouseX, mouseY);
	bool block = Drawing::Hook::RightClick(screen, up, mouseX, mouseY);
	if (onOverlay || Drawing::UI::RightClick(screen, up, mouseX, mouseY))
		return true;
	if (screen == Drawing::InGame && Drawing::StatsDisplay::Click(up, mouseX, mouseY))
		block = true;
	__raise BH::moduleManager->OnRightClick(up, mouseX, mouseY, &block);
	return block;
}

LONG WINAPI GameWindowEvent(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {

	bool blockEvent = false;

#ifdef BH_AGENT
	AgentDriver::ObserveMessage(uMsg, wParam);
#endif

	if (uMsg == WM_CHAR || uMsg == WM_SYSCHAR) {
		if (charBelongsToHook)
			return NULL;
	}

	// Which screen the message arrived on. Everything drawn says which screen it
	// is drawn on, and answers input on that screen and no other, so a window
	// laid out for a game cannot take a click on the login screen and a panel
	// laid out for the login screen cannot take one in a game.
	bool inGame = D2CLIENT_GetPlayerUnit() != NULL;
	Drawing::HookVisibility screen = inGame ? Drawing::InGame : Drawing::OutOfGame;

	// Outside a game D2Client is not running its input loop, so the position
	// everything is hit tested against is never updated and every click lands
	// wherever the cursor last was inside a game. The window is told where the
	// cursor is by every mouse message it gets, so that is where it is taken
	// from instead. In a game the game's own position still answers.
	if (!inGame &&
			(uMsg == WM_MOUSEMOVE || uMsg == WM_LBUTTONDOWN || uMsg == WM_LBUTTONUP ||
			 uMsg == WM_RBUTTONDOWN || uMsg == WM_RBUTTONUP)) {
		Drawing::Hook::SetMousePosition((int)(short)LOWORD(lParam),
			(int)(short)HIWORD(lParam));
	}

	int mouseX = Drawing::Hook::GetMouseX();
	int mouseY = Drawing::Hook::GetMouseY();

	if (uMsg == WM_LBUTTONDOWN) {
		leftPressKept = LeftPress(screen, mouseX, mouseY);
		leftHeldOnWindow = leftPressOnWindow || Drawing::Hook::ClickOnOverlay();
		blockEvent = leftPressKept;
	}

	// A button let go of outside the game's window sends no release.
	if (uMsg == WM_LBUTTONUP || (uMsg == WM_MOUSEMOVE && !(wParam & MK_LBUTTON)))
		leftHeldOnWindow = false;

	if (uMsg == WM_LBUTTONUP) {
		LeftRelease(screen, mouseX, mouseY);
		blockEvent = leftPressKept;
		leftPressKept = false;
	}

	if (uMsg == WM_RBUTTONDOWN) {
		rightPressKept = RightClick(screen, false, mouseX, mouseY);
		blockEvent = rightPressKept;
	}

	if (uMsg == WM_RBUTTONUP) {
		RightClick(screen, true, mouseX, mouseY);
		blockEvent = rightPressKept;
		rightPressKept = false;
	}

	if (uMsg == WM_MOUSEWHEEL) {
		// The wheel arrives in multiples of WHEEL_DELTA. The position it reports is in screen coordinates,
		// so use the game's cursor position like every other handler here.
		int notches = (int)(short)HIWORD(wParam) / WHEEL_DELTA;
		if (notches != 0 && Drawing::Hook::MouseWheel(screen, notches, mouseX, mouseY))
			blockEvent = true;
		// Over a window or an overlay the wheel is ours, even where nothing
		// scrolls or the turn is less than a notch.
		if (Drawing::UI::HasMouse(screen, mouseX, mouseY))
			blockEvent = true;
	}

	// In a game, nothing is offered a key while the chat box is open, which is
	// what keeps a typed message out of the hotkeys. Out of a game there is no
	// chat box, and no hotkey either: only what is drawn on the screen in front
	// of the player answers, which is how a panel on the login screen comes to be
	// typed into without the game's own boxes losing anything.
	//
	// BH's window procedure runs before the game's and returns without calling it
	// when something takes the key, so a control of ours out of a game really does
	// take the keystroke out of the game's hands. That is only safe because the
	// controls stand down while the game's own box has the caret.
	bool typing = inGame && D2CLIENT_GetUIState(UI_CHAT_CONSOLE);
	if (typing && uMsg == WM_CHAR && ChatLink::OnChatChar(wParam))
		return NULL;
	if (!typing) {
		if (uMsg == WM_KEYDOWN) {
			// Set either way: a key nothing took leaves its character to the
			// game, and a key taken a moment ago must not go on swallowing
			// characters it had nothing to do with.
			charBelongsToHook = Drawing::Hook::KeyClick(screen, false, wParam, lParam);
			if (charBelongsToHook)
				return NULL;
			if (inGame) {
				if (Drawing::StatsDisplay::KeyClick(false, wParam, lParam))
					return NULL;
				__raise BH::moduleManager->OnKey(false, wParam, lParam, &blockEvent);
			}
		}

		if (uMsg == WM_KEYUP) {
			if (Drawing::Hook::KeyClick(screen, true, wParam, lParam))
				return NULL;
			if (inGame) {
				if (Drawing::StatsDisplay::KeyClick(true, wParam, lParam))
					return NULL;
				__raise BH::moduleManager->OnKey(true, wParam, lParam, &blockEvent);
			}
		}
	}

	return blockEvent ? NULL : (LONG)CallWindowProcA(BH::OldWNDPROC, hWnd, uMsg, wParam, lParam);
}

BOOL ChatPacketRecv(DWORD dwSize,BYTE* pPacket) {
	bool blockPacket = false;
	__raise BH::moduleManager->OnChatPacketRecv(pPacket, &blockPacket);
	return !blockPacket;
}

BOOL __fastcall RealmPacketRecv(BYTE* pPacket) {
	bool blockPacket = false;
	__raise BH::moduleManager->OnRealmPacketRecv(pPacket, &blockPacket);
	return !blockPacket;
}

DWORD __fastcall GamePacketRecv(BYTE* pPacket, DWORD dwSize) {
	switch(pPacket[0])
	{
		case 0xAE: if(!BH::cGuardLoaded) return false; break;
		case 0x26: {
			char* pName = (char*)pPacket+10;
			char* pMessage = (char*)pPacket + strlen(pName) + 11;
			bool blockMessage = false;
			__raise BH::moduleManager->OnChatMsg(pName, pMessage, true, &blockMessage);
			} break;
	}
	bool blockPacket = false;
	__raise BH::moduleManager->OnGamePacketRecv(pPacket, &blockPacket);
	return !blockPacket;
}

DWORD __fastcall GameInput(wchar_t* wMsg)
{
	bool hasCmd = wcslen(wMsg) > 1 && wMsg[0] == '.';
	if(hasCmd)
	{
		wchar_t *buf = wMsg+1, *ctx = NULL, *seps = L" ";
		wchar_t* token = wcstok_s(buf, seps, &ctx);
		wchar_t* wparam = buf+wcslen(token)+1;
		int len = wcslen(wparam)+1;
		if(len > 0)
		{
			if(!BH::moduleManager->UserInput(token, wparam, true)) hasCmd = false;
		}
	}

	return hasCmd ? -1 : 0;
}

DWORD __fastcall ChannelInput(wchar_t* wMsg)
{
	bool hasCmd = wcslen(wMsg) > 1 && wMsg[0] == '.';
	if(hasCmd)
	{
		wchar_t *buf = wMsg+1, *ctx = NULL, *seps = L" ";
		wchar_t* token = wcstok_s(buf, seps, &ctx);
		wchar_t* wparam = buf+wcslen(token)+1;
		int len = wcslen(wparam)+1;
		if(len > 0)
		{
			if(!BH::moduleManager->UserInput(token, wparam, false)) hasCmd = false;
			D2WIN_SetControlText(*p_D2MULTI_ChatInputBox, L"");
		}
	}

	return hasCmd ? FALSE : TRUE;
}

BOOL __fastcall ChatHandler(char* user, char* msg)
{
	bool block = false;
	__raise BH::moduleManager->OnChatMsg(user, msg, false, &block);
	return block;
}

// The player's stat totals still count the stat that fell to nothing, so only
// the other stat is read.
BOOL __stdcall ItemSkillKept(DWORD stat, UnitAny* player, Skill* skill, BOOL total)
{
	int points = D2COMMON_GetSkillLevel(player, skill, total);
	WORD id = skill->pSkillInfo->wSkillId;
	bool oskill = stat == STAT_NONCLASSSKILL;
	int otherLevel = D2COMMON_GetUnitStat(player, oskill ? STAT_SINGLESKILL : STAT_NONCLASSSKILL, id);
	const SkillsTxt& record = (*p_D2COMMON_sgptDataTable)->pSkillsTxt[id];
	bool ofClass = (signed char)record.bClassId == (int)player->dwTxtFileNo;
	return ItemSkills::Kept(oskill ? ItemSkills::Grant::Oskill : ItemSkills::Grant::ClassSkill,
		points, otherLevel, ofClass);
}

// Adds what an image unpacked to onto its block, and leaves making room for it
// to the main thread, which does so before each block it asks for. An image
// read ahead is unpacked on Storm's thread.
void __fastcall ImageUnpacked(ImageCache* cache, ImageBlock* block, DWORD size, BOOL olderOfBoth)
{
	if (!cache->pLock)
		return;
	EnterCriticalSection(cache->pLock);
	block->dwSize += size;
	cache->dwUsed += size;
	LeaveCriticalSection(cache->pLock);
}
