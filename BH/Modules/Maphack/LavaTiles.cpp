#include "LavaTiles.h"
#include <cctype>
#include <cstring>
#include "../../D2Structs.h"

namespace LavaTiles {

namespace {

const char LavaFile[] = "\\act4\\lava\\floor.dt1";

// Act 4 palette: (4, 0, 0) and (252, 44, 0).
const unsigned char Black = 225;
const unsigned char Ember = 98;

// The yellows at the top of the lava's ramp, about one pixel in twenty.
bool Glows(unsigned char color) {
	return color == 104 || color == 111 || color == 168 || color == 237;
}

// A floor block: 256 pixels with nothing between them. Every other format is
// run-length encoded, with counts among the pixels.
const WORD IsometricBlock = 1;

char Folded(char c) {
	return c == '/' ? '\\' : (char)tolower((unsigned char)c);
}

}

bool IsLavaFile(const char* path) {
	if (!path)
		return false;
	size_t length = strlen(path);
	size_t tail = sizeof(LavaFile) - 1;
	if (length < tail)
		return false;
	const char* end = path + length - tail;
	for (size_t i = 0; i < tail; i++) {
		if (Folded(end[i]) != LavaFile[i])
			return false;
	}
	return true;
}

unsigned char Dark(unsigned char color) {
	return (Glows(color) || color == Ember) ? Ember : Black;
}

bool Darken(TileContext* tile) {
	if (!tile || !tile->bAnimated || !tile->pBlocks || !IsLavaFile(tile->szTileName))
		return false;

	for (DWORD i = 0; i < tile->dwSubBlocks; i++) {
		DT1SubBlock& block = tile->pBlocks[i];
		if (block.wTileFormat != IsometricBlock)
			continue;
		BYTE* pixels = (BYTE*)block.pDataOffset;
		for (DWORD p = 0; p < block.dwSubLength; p++)
			pixels[p] = Dark(pixels[p]);
	}
	return true;
}

}
