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

// Whether the load under way started in a game, and so is not shown.
bool hidden = false;

// Whether the frame is passed over, doing then what the draw does besides
// drawing. A game being joined loads the screen's art before its first frame
// (0x44477), so a frame that finds it not loaded is the first of a load that
// started in a game.
bool Suspend() {
	if (!*p_D2CLIENT_LoadingScreenCell)
		hidden = true;
	if (!hidden)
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

void Apply(bool skip) {
	if (skip)
		loadingFramePatch->Install();
	else
		loadingFramePatch->Remove();
}

void Unload() {
	loadingFramePatch->Remove();
}

void OnFrame() {
	hidden = false;
}

}

BOOL __stdcall LoadingFrameSuspended() {
	if (D2GFX_FrameSuspended())
		return TRUE;
	return LoadingScreen::Suspend();
}
