#include "LoadingScreen.h"
#include "../../D2Ptrs.h"
#include "../../Patch.h"

BOOL __stdcall LoadingFrameSuspended();

// D2Client 1.13c, early in the loading screen's draw (0xC1760):
//
//     call D2GFX_FrameSuspended     ; 0xC17B4
//     test eax, eax
//     jne 0xC1993                   ; to the end: no frame, the art not loaded
//
// The patch replaces the 5-byte call with one to LoadingFrameSuspended.
Patch* loadingFramePatch = new Patch(Call, D2CLIENT, { 0xC17B4, 0 }, (int)LoadingFrameSuspended, 5);

namespace LoadingScreen {

namespace {

bool skipInGame = false;
bool holdBackOnJoin = false;

// The load under way: whether one is, whether it started in a game, and when
// its first frame came up, by GetTickCount.
bool loading = false;
bool inGame = false;
DWORD started = 0;

// Whether the frame is passed over, doing then what the draw does besides
// drawing. A game being joined loads the screen's art before its first frame
// (0x44477), so a load whose first frame finds it not loaded started in a game.
bool Suspend() {
	if (!loading) {
		loading = true;
		inGame = !*p_D2CLIENT_LoadingScreenCell;
		started = GetTickCount();
	}
	if (inGame ? !skipInGame : !holdBackOnJoin || GetTickCount() - started >= JoinHeldBack)
		return false;

	// The game's next frame frees the art, and freeing it is what sets the new
	// act's palette.
	if (!*p_D2CLIENT_LoadingScreenCell)
		D2CLIENT_LoadLoadingScreen();
	// A drawn frame lets go of the mouse, so that a button held through the load
	// does not go on walking or casting in the new act.
	*p_D2CLIENT_LeftButtonDown = 0;
	*p_D2CLIENT_RightButtonDown = 0;
	*p_D2CLIENT_LeftButtonHeld = 0;
	*p_D2CLIENT_RightButtonHeld = 0;
	return true;
}

}

void Apply(bool inGameLoads, bool joins) {
	skipInGame = inGameLoads;
	holdBackOnJoin = joins;
	if (skipInGame || holdBackOnJoin)
		loadingFramePatch->Install();
	else
		loadingFramePatch->Remove();
}

void Unload() {
	loadingFramePatch->Remove();
}

void OnFrame() {
	loading = false;
}

}

BOOL __stdcall LoadingFrameSuspended() {
	if (D2GFX_FrameSuspended())
		return TRUE;
	return LoadingScreen::Suspend();
}
