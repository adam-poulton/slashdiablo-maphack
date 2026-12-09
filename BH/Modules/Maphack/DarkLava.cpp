#include "DarkLava.h"
#include "LavaTiles.h"
#include "../../D2Ptrs.h"

void TileLoaded_Interception();

// D2CMP 1.13c, the end of ordinal 10106, which every renderer calls for a tile
// it is about to draw. Reached only when the tile's blocks were not in the
// cache and have just been read from its file:
//
//     mov ecx, ebx                  ; the tile
//     call FixTileBlocks            ; each block's offset becomes a pointer
//     pop edi
//     pop esi
//     mov eax, 1
//
// The patch replaces the 5-byte call with one to TileLoaded_Interception.
Patch* tileLoadedPatch = new Patch(Call, D2CMP, { 0xBD5D, 0 }, (int)TileLoaded_Interception, 5);

namespace DarkLava {

namespace {

// How the lava in D2CMP's cache was read, which is what the setting is
// measured against.
bool applied = false;

void EvictLava() {
	for (TileProject* project = *p_D2CMP_TileProjects; project; project = project->pNext) {
		if (project->pLibrary && LavaTiles::IsLavaFile(project->szName))
			D2CMP_EvictLibraryTiles(project->pLibrary);
	}
}

}

void Apply(bool dark) {
	if (dark)
		tileLoadedPatch->Install();
	else
		tileLoadedPatch->Remove();

	if (applied == tileLoadedPatch->IsInstalled())
		return;
	applied = tileLoadedPatch->IsInstalled();
	EvictLava();
}

void Unload() {
	tileLoadedPatch->Remove();
}

}

void __fastcall TileLoaded(TileContext* tile) {
	LavaTiles::Darken(tile);
}

void __declspec(naked) TileLoaded_Interception() {
	__asm {
		push ecx
		call D2CMP_FixTileBlocks_I
		pop ecx
		jmp TileLoaded
	}
}
