#include "MovementMode.h"
#include "MoveClick.h"
#include "../Settings/SettingsRegistry.h"
#include "../../BH.h"
#include "../../Constants.h"
#include "../../D2Ptrs.h"

void ClickTarget_Interception();

// D2Client 1.13c, in the function every click on the game world goes through
// (0x1BF20, stdcall: button, x, y, flags), where it asks what is under the
// cursor:
//
//     call D2CLIENT_GetSelectedUnit    ; 0x1BF94, eax = the unit or NULL
//     mov ecx, [esp+0x38]              ; x
//
// At the call the button is at [esp+0x34] and the flags at [esp+0x40], and the
// flags are not read until after it. The patch replaces the 5-byte call with one
// to ClickTarget_Interception.
Patch* clickTargetPatch = new Patch(Call, D2CLIENT, { 0x1BF94, 0 }, (int)ClickTarget_Interception, 5);

unsigned int MovementMode::moveKey;
bool MovementMode::teleportToCursor;

void __declspec(naked) ClickTarget_Interception()
{
	/*
	The call's return address is on top of the click function's frame, so each
	of its arguments is 4 further out than at the call, and 4 more for the push
	here. Only eax, ecx and edx are dead at the call, as they are across the
	function this stands in for.
	*/
	__asm
	{
		LEA EAX, [ESP + 0x44]
		PUSH EAX
		PUSH DWORD PTR [ESP + 0x3C]
		CALL MovementMode::ClickTarget
		RET
	}
}

void MovementMode::OnLoad() {
	LoadConfig();

	Settings::AddHeading(GetName(), Settings::Category::Input, "Movement");
	Settings::AddKey(GetName(), Settings::Category::Input, "Movement Mode", "Movement mode", &moveKey,
		"Hold it and left click to walk to where you click, whatever is under the "
		"cursor: nothing there is attacked, talked to, opened or picked up, and "
		"Shift does not hold you in place. The right button is unchanged.");
	Settings::AddBool(GetName(), Settings::Category::Input, "Movement Mode Teleport",
		"Movement mode while teleporting", &teleportToCursor,
		"With Teleport on the right button, a right click teleports to where the "
		"cursor is, whatever is under it, so a chest or a shrine passing under the "
		"cursor does not stop you while the button is held. Needs no key.");
}

void MovementMode::OnUnload() {
	clickTargetPatch->Remove();
}

void MovementMode::LoadConfig() {
	teleportToCursor = false;
	BH::config->ReadKey("Movement Mode", "None", moveKey);
	BH::config->ReadBoolean("Movement Mode Teleport", teleportToCursor);
}

void MovementMode::OnSettingsChanged(const vector<string>& keys) {
	ApplyPatch();
}

// The patch stands in code only the game's main thread runs, which is also the
// thread the settings poll calls from, so it is never written under code that
// is running it.
void MovementMode::ApplyPatch() {
	if (moveKey || teleportToCursor)
		clickTargetPatch->Install();
	else
		clickTargetPatch->Remove();
}

void MovementMode::OnKey(bool up, BYTE key, LPARAM lParam, bool* block) {
	if (key == 0 || key != moveKey)
		return;
	// The game reads Shift, Ctrl and Alt as keys held, for its own clicks as much
	// as for this one, so it goes on being told of them.
	if (key == VK_SHIFT || key == VK_CONTROL || key == VK_MENU)
		return;
	*block = true;
}

// Asked on the game's main thread, whose own messages are what the key's state
// is kept from. Not while the chat box is open, where a key is a letter of the
// message and no hotkey answers.
bool MovementMode::Held() {
	unsigned int key = moveKey;
	return key != 0 && (GetKeyState((int)key) & 0x8000) != 0 &&
		!D2CLIENT_GetUIState(UI_CHAT_CONSOLE);
}

unsigned int MovementMode::RightSkill() {
	UnitAny* player = D2CLIENT_GetPlayerUnit();
	if (!player || !player->pInfo || !player->pInfo->pRightSkill ||
			!player->pInfo->pRightSkill->pSkillInfo)
		return MoveClick::NO_SKILL;
	return player->pInfo->pRightSkill->pSkillInfo->wSkillId;
}

UnitAny* __stdcall MovementMode::ClickTarget(DWORD button, DWORD* flags) {
	unsigned int clickFlags = *flags;
	if (MoveClick::Walks(Held(), button, &clickFlags)) {
		*flags = clickFlags;
		return NULL;
	}
	if (MoveClick::TeleportsToCursor(teleportToCursor, button, RightSkill()))
		return NULL;
	return D2CLIENT_GetSelectedUnit();
}
