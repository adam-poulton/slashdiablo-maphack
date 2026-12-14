#pragma once

// The loading screen, kept off the screen while an act loads in the middle of a
// game: through a waypoint or a portal to another act, or the way on at the end
// of one. The last frame of the game stays up until the new act's first is drawn.
// Joining a game still shows it.
//
// D2Client 1.13c draws the screen (0xC1760) as it takes the packet that loads an
// act (from 0x44026) and every 32 rooms as it reads the act's rooms (from
// 0x6D071), each time a whole frame put on the screen. Each of those first asks
// D2GFX whether to draw at all, and the answer is given here instead: a frame of
// a load that started in a game is not drawn, and the rest of the load goes on as
// the game's own.
namespace LoadingScreen {

// Shows the loading screen or keeps it off. From the game loop.
void Apply(bool skip);

void Unload();

// The game or its menus drew a frame, so no load is under way. From the thread
// that draws them.
void OnFrame();

}
