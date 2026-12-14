#include "TownReveal.h"
#include "Maphack.h"
#include "../../D2Ptrs.h"
#include "../../Patch.h"

void __stdcall RevealTownRoom(Room1* room);

// D2Client 1.13c 0x62AA0, void __stdcall (Room1*): the callback the client gives
// D2Common for a town's rooms, reached only through that pointer (pushed at
// 0x43FB9). The jump replaces its first instruction, a 5-byte load.
Patch* townRoomPatch = new Patch(Jump, D2CLIENT, { 0x62AA0, 0 }, (int)RevealTownRoom, 5);

namespace TownReveal {

namespace {

// Whether a town's reveal has taken the automap off the layer it was on.
bool moved = false;

}

void Install() {
	townRoomPatch->Install();
}

void Unload() {
	townRoomPatch->Remove();
}

void OnLoop() {
	if (!moved)
		return;

	UnitAny* unit = D2CLIENT_GetPlayerUnit();
	if (!unit || !unit->pPath || !unit->pPath->pRoom1 || !unit->pPath->pRoom1->pRoom2
			|| !unit->pPath->pRoom1->pRoom2->pLevel)
		return;

	moved = false;
	Maphack::InitLayer(unit->pPath->pRoom1->pRoom2->pLevel->dwLevelNo);
}

}

void __stdcall RevealTownRoom(Room1* room) {
	AutomapLayer* before = *p_D2CLIENT_AutomapLayer;
	AutomapLayer* layer = Maphack::InitLayer(D2COMMON_GetLevelNoFromRoom(room));
	if (!layer)
		return;
	if (before && before != layer)
		TownReveal::moved = true;
	D2CLIENT_RevealAutomapRoom(room, TRUE, layer);
}
