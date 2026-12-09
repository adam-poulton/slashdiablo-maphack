#pragma once

struct TileContext;

// The lava of Act 4, drawn black with a few embers in place of bright and
// churning.
//
// The River of Flame and the Chaos Sanctuary floor their lava with the animated
// tiles of data\global\tiles\Act4\Lava\Floor.dt1, eighty of them: eight pieces
// of ground in ten frames each. Dark lava is those same tiles with every pixel
// recoloured, the brightest yellows to one orange and all the rest to one near
// black, so the embers still drift as the lava did. It is the look of the
// "Remove Eye Straining Lava" data patch from lewds.site, which ships the file
// with exactly this recolouring done to it.
namespace LavaTiles {

// Whether a tile file is the one holding the lava. The game names it with
// either slash and in any case, after whatever folder its data is read from.
bool IsLavaFile(const char* path);

// What a pixel of lava becomes, as an index into the Act 4 palette. A pixel
// already recoloured stays as it is, so tiles from a patched file, and tiles
// recoloured twice, come out the same.
unsigned char Dark(unsigned char color);

// Recolours a tile whose blocks are loaded, if it is lava. Returns whether it
// was.
bool Darken(TileContext* tile);

}
