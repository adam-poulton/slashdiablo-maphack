#include "CubePickup.h"
#include "GameRoom.h"
#include "../Settings/SettingsRegistry.h"
#include "../../BH.h"
#include "../../Constants.h"
#include "../../D2Helpers.h"
#include "../../D2Ptrs.h"

void SendPickup_Interception();

// D2Client 1.13c, where a click on an item on the ground asks the server for it:
//
//     movzx eax, byte ptr [0xFAD84]    ; whether the inventory is open
//     push eax                         ; non-zero for the item on the cursor
//     mov edx, ebx                     ; the item's id
//     mov ecx, 4                       ; UNIT_ITEM
//     mov al, 0x16
//     call 0x148E0                     ; sends the 13 byte packet
//
// Every pickup by click is sent from here. The patch replaces the 5-byte call
// with one to SendPickup_Interception.
static Patch* sendPickupPatch = new Patch(Call, D2CLIENT, { 0x2AE05, 0 }, (int)SendPickup_Interception, 5);

bool CubePickup::enabled;
PickupFlow::Flow CubePickup::flow;
std::atomic<bool> CubePickup::joined(false);

void __declspec(naked) SendPickup_Interception()
{
	/*
	Changes the call's one stack argument and goes on to the function called,
	which returns to the client and takes the argument off the stack. That is
	at 4 past the return address, and 12 further for the registers kept here.
	*/
	__asm
	{
		PUSH EAX
		PUSH ECX
		PUSH EDX
		PUSH DWORD PTR [ESP + 0x10]
		PUSH EDX
		CALL CubePickup::ToCursor
		MOV [ESP + 0x10], EAX
		POP EDX
		POP ECX
		POP EAX
		JMP D2CLIENT_SendPacket13_I
	}
}

void CubePickup::OnLoad() {
	LoadConfig();

	Settings::AddBool(GetName(), Settings::Section::ControlsClicks, "Pickup To Cube",
		"Pick up to cube when full", &enabled,
		"With your inventory closed and full, items you pick up go into the Horadric Cube. "
		"The cube has to be in your inventory and have room.");
}

void CubePickup::OnUnload() {
	sendPickupPatch->Remove();
}

void CubePickup::LoadConfig() {
	enabled = false;
	BH::config->ReadBoolean("Pickup To Cube", enabled);
}

void CubePickup::OnSettingsChanged(const vector<string>& keys) {
	ApplyPatch();
}

// An item already asked for when the setting is switched off is still seen to,
// or it would be left on the cursor.
void CubePickup::ApplyPatch() {
	if (enabled)
		sendPickupPatch->Install();
	else
		sendPickupPatch->Remove();
}

DWORD __stdcall CubePickup::ToCursor(DWORD itemId, DWORD toCursor) {
	UnitAny* player = D2CLIENT_GetPlayerUnit();
	UnitAny* item = D2CLIENT_FindServerSideUnit(itemId, UNIT_ITEM);
	int column, row;
	bool forCube = !toCursor &&
		player && player->pInventory && item && item->pItemData &&
		!D2CLIENT_GetCursorItem() &&
		GameRoom::InCube(player, item, &column, &row) &&
		!GameRoom::Takes(player, item);

	flow.Asked(itemId, forCube);
	return forCube ? 1 : toCursor;
}

void CubePickup::OnGameJoin() {
	joined = true;
}

void CubePickup::OnLoop() {
	if (joined.exchange(false))
		flow.Reset();
	if (!flow.Active())
		return;

	UnitAny* player = D2CLIENT_GetPlayerUnit();
	if (!player || !player->pInventory)
		return;

	// The cube is looked at again: the walk to the item can have changed what is
	// in it, or lost it.
	UnitAny* held = D2CLIENT_GetCursorItem();
	DWORD heldId = held ? held->dwUnitId : 0;
	int column = 0, row = 0;
	bool roomInCube = flow.Awaits(heldId) && held->pItemData &&
		GameRoom::InCube(player, held, &column, &row);

	switch (flow.Observe(heldId, D2CLIENT_GetUIState(UI_INVENTORY) != 0, roomInCube,
			GetTickCount())) {
	case PickupFlow::Step::PutInCube:
		PutItemInStorage(heldId, column, row, STORAGE_CUBE);
		break;
	case PickupFlow::Step::Drop:
		DropItem(heldId);
		break;
	default:
		break;
	}
}
