#pragma once

// The loading screen, kept off the screen where it only costs time.
//
// While an act loads in the middle of a game: through a waypoint or a portal to
// another act, or the way on at the end of one. The last frame of the game stays
// up until the new act's first is drawn.
//
// And for the first half second of a game being joined, which is longer than a
// single player game takes to load. The screen stays black, and a game that
// takes longer shows the loading screen from then on. Each of its frames waits
// on the renderer, so not drawing them brings the game's first frame sooner.
//
// D2Client 1.13c draws the screen (0xC1760) as it takes the packet that loads an
// act (from 0x44026) and every 32 rooms as it reads the act's rooms (from
// 0x6D071), each time a whole frame put on the screen. Each of those first asks
// D2GFX whether to draw at all, and the answer is given here instead: a frame
// that is kept off is not drawn, and the rest of the load goes on as the game's
// own.
namespace LoadingScreen {

// How long a game being joined goes without its loading screen, in milliseconds.
const unsigned int JoinHeldBack = 500;

// Which loads the loading screen is kept off: those that start in a game, and
// the start of a game being joined. From the game loop.
void Apply(bool skipInGame, bool holdBackOnJoin);

void Unload();

// The game or its menus drew a frame, so no load is under way. From the thread
// that draws them.
void OnFrame();

}
