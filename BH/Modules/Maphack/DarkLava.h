#pragma once

// Dark lava in the running game: see LavaTiles.h for what it is.
//
// D2CMP reads a tile's pixels from its .dt1 the first time a renderer draws it
// and keeps them in a cache, and a renderer that draws with textures keeps one
// of each tile for as long as D2CMP keeps its pixels. So the lava is recoloured
// as D2CMP reads it, which every renderer then sees, and turning it on or off
// drops the lava from D2CMP's cache to have it read again.
namespace DarkLava {

// Makes the lava dark or the game's own, at once where it is on screen. From
// the game loop, which is the thread D2CMP's cache belongs to.
void Apply(bool dark);

// Stops recolouring. Lava already read stays as it is until the game drops it.
void Unload();

}
