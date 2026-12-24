#include "QuickCast.h"
#include <atomic>
#include <vector>
#include "CastHold.h"
#include "../Settings/SettingsRegistry.h"
#include "../../BH.h"
#include "../../Constants.h"
#include "../../D2Ptrs.h"
#include "../../Drawing.h"
#include "../../Patch.h"

// D2CLIENT_ClickMap's MouseFlag is the button, the left one from 0 and the right
// one from 3, plus what it did.
#define CLICK_LEFT		0
#define CLICK_RIGHT		3
#define CLICK_PRESS		0
#define CLICK_HELD		1
#define CLICK_RELEASE	2

// D2CLIENT_ClickMap's Type for a click made standing still, as Shift does.
#define CLICK_STAND_STILL	4

// D2CLIENT_MapClickPressed for a click pressed on a unit.
#define PRESSED_ON_UNIT		2

// UnitAny::dwFlags of a unit that has died, as the game's own test of a corpse
// reads it (0xA5440).
#define UNIT_FLAG_DEAD		0x10000

void SkillKey_Interception();
void HeldClicks_Interception();

// D2Client 1.13c, the handler of each skill key, Skill 1 first. Past its checks
// that the key means anything now (among them a living player, and not the
// skill popup, where the key is bound to the skill pointed at) each one loads
// its slot into esi and makes this call to SelectHotkeySkill. Stepping to the
// next or previous skill calls SelectHotkeySkill from elsewhere (0x3D764), which
// is why the hook is on these calls and not on the function.
static const int SkillKeyCalls[CastHold::SLOTS] = {
	0x3ADDC, 0x3AD9F, 0x3AD5F, 0x3AD1F, 0x3ACDF, 0x3AC9F, 0x3AC5F, 0x3AC1F,
	0x3ABDF, 0x3ABA8, 0x3AB68, 0x3AB28, 0x3AAE8, 0x3AAA8, 0x3AA68, 0x3AA28,
};

// D2Client 1.13c, in the game's loop just ahead of where it calls ClickMap for
// each mouse button that is down:
//
//     call 0xAB7D0                  ; LoopBeforeClicks
//     cmp  [LeftButtonDown], ebx
//     ...
//
// A cast made here is made as often as a held button's, and before one: the
// game takes a single click a pass, so a held key is served ahead of a held
// button. A held button's own click comes straight after, on whatever was
// selected for it here.
static Patch* loopPatch = new Patch(Call, D2CLIENT, { 0x44BDA, 0 },
	(int)HeldClicks_Interception, 5);

static std::vector<Patch*>& SkillKeyPatches() {
	static std::vector<Patch*> patches;
	if (patches.empty()) {
		for (int slot = 0; slot < CastHold::SLOTS; slot++)
			patches.push_back(new Patch(Call, D2CLIENT, { SkillKeyCalls[slot], 0 },
				(int)SkillKey_Interception, 5));
	}
	return patches;
}

// Everything below is the game's main thread: its window procedure, which runs
// the skill keys' handlers, and its loop.
static CastHold::Hold hold;
static bool pressedLeft = false;	// the button of the skill key's click in progress
static CastHold::LeftButton leftButton;

// A held buff's round of the allies. aiming is whether a click was aimed on
// this pass of the loop and wasAiming on the one before, and aimedAlly who it
// was aimed at, if at an ally.
static CastHold::BuffRound buffRound;
static CastHold::SkillUse skillUse;
static bool aiming = false;
static bool wasAiming = false;
static bool aimedAtAlly = false;
static unsigned long long aimedAlly = 0;

// The settings as the loop reads them.
static bool mouseCasts = false;
static bool findsCorpses = false;
static bool buffsAllies = false;

// Set by OnGameJoin(), which runs on BH's own thread, and acted on by the loop.
static std::atomic<bool> joined(false);

static void __stdcall SkillKeyPressed(int slot) {
	hold.Begin(slot);
}

// Whether a key the slot is bound to is down. Asked of Windows rather than
// followed through key messages, as the game does for its own held keys
// (0x43310): a key let go while the window was not looking is still let go.
static bool KeyDown(int slot) {
	const DWORD function = (DWORD)CastHold::KeyFunction(slot);
	for (int i = 0; i < KEY_BINDINGS; i++) {
		const KeyBinding& binding = p_D2CLIENT_KeyBindings[i];
		if (binding.nHotkey != function)
			continue;
		const int key = CastHold::VirtualKey(binding.wKey);
		if (key != 0 && (GetAsyncKeyState(key) & 0x8000))
			return true;
	}
	return false;
}

static unsigned int SlotsDown() {
	unsigned int slots = 0;
	for (int slot = 0; slot < CastHold::SLOTS; slot++) {
		if (KeyDown(slot))
			slots |= 1u << slot;
	}
	return slots;
}

static void __declspec(naked) __fastcall SelectSkill(int slot)
{
	__asm
	{
		push esi
		mov esi, ecx
		call D2CLIENT_SelectHotkeySkill_I
		pop esi
		ret
	}
}

// Whether the player is in a state to use a skill on the map. The game will
// not use one with an item on the cursor, and a press of the left button would
// drop the item (0x1BE5A).
static bool CanAct() {
	UnitAny* player = D2CLIENT_GetPlayerUnit();
	if (!player || !player->pInfo || !player->pAct ||
			player->dwMode == PLAYER_MODE_DEATH || player->dwMode == PLAYER_MODE_DEAD)
		return false;
	return *p_D2CLIENT_MapInput && !D2CLIENT_GetCursorItem();
}

static Skill* SkillOn(bool left) {
	Info* info = D2CLIENT_GetPlayerUnit()->pInfo;
	return left ? info->pLeftSkill : info->pRightSkill;
}

// Whether the slot's skill is the one on its button and can be used now.
static bool CanCast(int slot) {
	if (!CanAct())
		return false;

	const DWORD skill = p_D2CLIENT_HotkeySkill[slot];
	if (skill == (DWORD)-1)
		return false;
	Skill* selected = SkillOn(p_D2CLIENT_HotkeyLeft[slot] != 0);
	return selected && selected->pSkillInfo && selected->pSkillInfo->wSkillId == skill;
}

// Whether a click where the cursor is would be one on the map: not on a window
// or a menu of BH's, and not on one of the game's side panels.
static bool CursorOnMap() {
	const unsigned int x = *p_D2CLIENT_MouseX;
	const unsigned int y = *p_D2CLIENT_MouseY;
	if (Drawing::UI::HasMouse(Drawing::InGame, x, y))
		return false;
	return !CastHold::OnPanel(*p_D2CLIENT_PanelsOpen, (int)x, (int)y,
		(int)*p_D2CLIENT_ScreenSizeX, (int)*p_D2CLIENT_ScreenSizeY);
}

// Skill::pSkillInfo is the skill's row of Skills.txt as the game holds it
// (D2Common #10858). The top byte of the flags at its 0x04 is what the skill
// can be used on, which the game's own click and hover test (0x1B8A6, 0xA51F0,
// 0xA5B90), and the word at 0x80 is its aurastate, the state it leaves on its
// target, 0xFFFF for none.
#define SKILL_TARGETS			7
#define SKILL_TARGETS_CORPSE	0x01
#define SKILL_TARGETS_PET		0x02
#define SKILL_TARGETS_ALLY		0x04
#define SKILL_AURA_STATE		0x80

static const BYTE* Record(Skill* skill) {
	return skill ? (const BYTE*)skill->pSkillInfo : NULL;
}

static bool NeedsCorpse(Skill* skill) {
	const BYTE* record = Record(skill);
	return record && (record[SKILL_TARGETS] & SKILL_TARGETS_CORPSE);
}

// The state a skill puts on an ally it is cast on, or -1 for a skill that is
// not such a buff. Enchant is the one the game ships.
static int BuffOf(Skill* skill) {
	const BYTE* record = Record(skill);
	if (!record || !(record[SKILL_TARGETS] & (SKILL_TARGETS_PET | SKILL_TARGETS_ALLY)))
		return -1;
	const WORD state = *(const WORD*)(record + SKILL_AURA_STATE);
	return state == 0 || state == 0xFFFF ? -1 : state;
}

static bool IsDead(UnitAny* unit) {
	if (unit->dwFlags & UNIT_FLAG_DEAD)
		return true;
	if (unit->dwType == UNIT_MONSTER)
		return unit->dwMode == NPC_MODE_DEATH || unit->dwMode == NPC_MODE_DEAD;
	return unit->dwType == UNIT_PLAYER &&
		(unit->dwMode == PLAYER_MODE_DEATH || unit->dwMode == PLAYER_MODE_DEAD);
}

static bool IsCorpse(UnitAny* unit) {
	return unit->dwType == UNIT_MONSTER && IsDead(unit);
}

static BOOL __declspec(naked) __fastcall IsPetTarget(UnitAny* player, UnitAny* unit)
{
	__asm
	{
		push edi
		mov eax, ecx
		mov edi, edx
		call D2CLIENT_IsPetTarget_I
		pop edi
		ret
	}
}

static BOOL __declspec(naked) __fastcall IsAllyTarget(UnitAny* player, UnitAny* unit)
{
	__asm
	{
		push esi
		push edi
		mov esi, ecx
		mov edi, edx
		call D2CLIENT_IsAllyTarget_I
		pop edi
		pop esi
		ret
	}
}

// Whether a buff on a mouse button can be cast on a unit, by the game's own
// tests of that: a living pet of the player's, or one of the party or theirs.
static bool IsAlly(UnitAny* player, UnitAny* unit) {
	if (unit == player || IsDead(unit) ||
			(unit->dwType != UNIT_PLAYER && unit->dwType != UNIT_MONSTER))
		return false;
	return D2CLIENT_UnitSelectable(unit, 0, 0, 0) &&
		(IsPetTarget(player, unit) || IsAllyTarget(player, unit));
}

// Players and monsters are numbered apart.
static unsigned long long KeyOf(UnitAny* unit) {
	return ((unsigned long long)unit->dwType << 32) | unit->dwUnitId;
}

static void __declspec(naked) __fastcall ScreenToMap(long* x, long* y)
{
	__asm
	{
		push ebx
		push edi
		mov ebx, ecx
		mov edi, edx
		call D2CLIENT_ClickMap_III
		pop edi
		pop ebx
		ret
	}
}

static POINT CursorOnTheMap() {
	long x = (long)*p_D2CLIENT_MouseX;
	long y = (long)*p_D2CLIENT_MouseY;
	ScreenToMap(&x, &y);
	POINT point = { x, y };
	return point;
}

// The corpse nearest the cursor that a skill on a mouse button could be used
// on, by the game's own test of that, or NULL with none in range.
static UnitAny* NearestCorpse() {
	const POINT cursor = CursorOnTheMap();

	CastHold::Nearest nearest((int)cursor.x, (int)cursor.y, CastHold::CORPSE_RANGE);
	UnitAny* corpse = NULL;
	for (Room1* room = D2CLIENT_GetPlayerUnit()->pAct->pRoom1; room; room = room->pRoomNext) {
		for (UnitAny* unit = room->pUnitFirst; unit; unit = unit->pListNext) {
			if (IsCorpse(unit) && D2CLIENT_UnitSelectable(unit, 0, 0, 0) &&
					nearest.Offer(D2CLIENT_GetUnitX(unit), D2CLIENT_GetUnitY(unit)))
				corpse = unit;
		}
	}
	return corpse;
}

// The ally a held buff goes to next, the player among them, or NULL with none
// in range of the cursor.
static UnitAny* NextAlly(int state) {
	static std::vector<CastHold::Ally> allies;
	static std::vector<UnitAny*> units;
	allies.clear();
	units.clear();

	UnitAny* player = D2CLIENT_GetPlayerUnit();
	const auto add = [&](UnitAny* unit) {
		const CastHold::Ally ally = { KeyOf(unit), D2CLIENT_GetUnitX(unit), D2CLIENT_GetUnitY(unit),
			D2COMMON_GetUnitState(unit, (DWORD)state) != 0 };
		allies.push_back(ally);
		units.push_back(unit);
	};
	add(player);
	for (Room1* room = player->pAct->pRoom1; room; room = room->pRoomNext) {
		for (UnitAny* unit = room->pUnitFirst; unit; unit = unit->pListNext) {
			if (IsAlly(player, unit))
				add(unit);
		}
	}

	const POINT cursor = CursorOnTheMap();
	const int next = buffRound.Next(allies, (int)cursor.x, (int)cursor.y, CastHold::ALLY_RANGE);
	return next < 0 ? NULL : units[next];
}

// Makes a unit the target of the click, and locks it, which keeps it lit as
// the target until the click is made or GetSelectedUnit finds it gone.
static void Select(UnitAny* unit) {
	*p_D2CLIENT_SelectedUnitId = unit->dwUnitId;
	*p_D2CLIENT_SelectedUnitType = unit->dwType;
	*p_D2CLIENT_HasSelectedUnit = 1;
	*p_D2CLIENT_SelectionLocked = 1;
}

// Gives the click about to be made on a button its target, as a press where
// the cursor is now would find it.
//
// The game's held click goes on using the unit selected when the button went
// down, and once a click has landed on open ground the selection is locked
// empty until the button comes up. So the selection is unlocked here and the
// game's own search under the cursor run again, on every pass of a held cast.
static void Aim(bool left, bool held) {
	Skill* skill = SkillOn(left);
	const bool corpses = findsCorpses && NeedsCorpse(skill);
	const int buff = buffsAllies ? BuffOf(skill) : -1;

	aiming = true;
	aimedAtAlly = false;

	UnitAny* player = D2CLIENT_GetPlayerUnit();
	UnitAny* unit = D2CLIENT_GetSelectedUnit();
	const bool pressedOn = *p_D2CLIENT_SelectionLocked && unit;

	// A unit the click was pressed on stays its target while it can be one,
	// wherever the cursor goes, as the game has it. A corpse is used up at
	// once and a buff is for the next ally, so those are aimed afresh every
	// time.
	if (pressedOn && !corpses && buff < 0)
		return;

	// The mouse's own press of a buff was a turn already: of the ally it was
	// on, or of the player, who a buff cast at the ground goes to.
	if (buff >= 0 && held && !wasAiming) {
		if (pressedOn && IsAlly(player, unit))
			buffRound.Used(KeyOf(unit));
		else if (*p_D2CLIENT_MapClickPressed != PRESSED_ON_UNIT)
			buffRound.Used(KeyOf(player));
	}

	*p_D2CLIENT_SelectionLocked = 0;
	D2CLIENT_SelectUnitUnderCursor();
	unit = D2CLIENT_GetSelectedUnit();

	if (corpses && !(unit && IsCorpse(unit))) {
		if (UnitAny* corpse = NearestCorpse()) {
			Select(corpse);
			return;
		}
	}

	if (buff >= 0) {
		// A press on an ally is for that ally, whether or not it has the buff.
		UnitAny* ally = !held && unit && IsAlly(player, unit) ? unit : NextAlly(buff);
		if (ally) {
			aimedAtAlly = true;
			aimedAlly = KeyOf(ally);
			// The game gives a buff cast at the ground to the player.
			if (ally == player)
				*p_D2CLIENT_HasSelectedUnit = 0;
			else
				Select(ally);
			return;
		}
	}

	// The game drops a held click on anything but a monster or a player
	// (0x185E0), which would stop the cast for as long as the cursor crossed
	// an item or a chest. Such a click is made on the ground beneath instead.
	if (held && unit && unit->dwType != UNIT_PLAYER && unit->dwType != UNIT_MONSTER)
		*p_D2CLIENT_HasSelectedUnit = 0;
}

// A skill on the left button is cast standing still. Without that the left
// button walks to wherever it is not pointing at something to use the skill on.
static void SendClick(DWORD stage) {
	DWORD type = D2CLIENT_GetClickType();
	if (pressedLeft)
		type |= CLICK_STAND_STILL;
	D2CLIENT_ClickMap((pressedLeft ? CLICK_LEFT : CLICK_RIGHT) + stage,
		*p_D2CLIENT_MouseX, *p_D2CLIENT_MouseY, type);
}

static void SendRelease() {
	// With the mouse button itself down the click is the button's, and ends
	// when it comes up.
	if (*(pressedLeft ? p_D2CLIENT_LeftButtonDown : p_D2CLIENT_RightButtonDown))
		return;
	SendClick(CLICK_RELEASE);
}

static void EndCast() {
	if (hold.Pressed() >= 0)
		SendRelease();
	hold.Reset();
}

// Makes the pass's click for a skill key, if one is held or waiting. Whether
// there was one, which leaves none for a mouse button.
static bool KeyClick() {
	const int pressed = hold.Pressed();
	if (pressed < 0 && hold.Waiting() < 0)
		return false;

	hold.KeysDown(SlotsDown());
	const int waiting = hold.Waiting();
	if (hold.Resuming() && CanAct())
		SelectSkill(waiting);

	// A held cast carries on with the cursor over a panel, and one gone back to
	// is still held.
	const bool canKeep = pressed >= 0 && CanCast(pressed);
	const bool canPress = waiting >= 0 && CanCast(waiting) &&
		(hold.Resuming() || CursorOnMap());
	const UnitAny* player = D2CLIENT_GetPlayerUnit();
	const bool canBegin = player && CastHold::CanBegin(player->dwMode);

	switch (hold.Step(canKeep, canPress, canBegin)) {
		case CastHold::Press:
			pressedLeft = p_D2CLIENT_HotkeyLeft[waiting] != 0;
			Aim(pressedLeft, false);
			SendClick(CLICK_PRESS);
			return true;
		case CastHold::Keep:
			// The mouse button coming up, or a click the game dropped, leaves no
			// click in progress for a held one to carry on.
			if (*p_D2CLIENT_MapClickPressed) {
				Aim(pressedLeft, true);
				SendClick(CLICK_HELD);
			} else {
				Aim(pressedLeft, false);
				SendClick(CLICK_PRESS);
			}
			return true;
		case CastHold::Release:
			SendRelease();
			return true;
		default:
			return false;
	}
}

// Aims the click the game is about to make for a held mouse button. It gives
// the left button its click first and takes one a pass (0x44BDF), so the right
// button is aimed only with the left one up.
static void AimHeldButton(bool leftCasts) {
	// A button that went down off the map has no click in progress to carry on.
	if (!*p_D2CLIENT_MapClickPressed || !CanAct())
		return;

	if (*p_D2CLIENT_LeftButtonDown) {
		if (leftCasts)
			Aim(true, true);
	} else if (*p_D2CLIENT_RightButtonDown) {
		Aim(false, true);
	}
}

static void Tick() {
	if (joined.exchange(false))
		hold.Reset();

	// Followed on every pass, so that how a hold of the left button began is
	// known for as long as it lasts.
	const bool leftCasts = leftButton.Step(*p_D2CLIENT_LeftButtonDown != 0,
		*p_D2CLIENT_MapClickPressed == PRESSED_ON_UNIT,
		(D2CLIENT_GetClickType() & CLICK_STAND_STILL) != 0);

	// A use of the skill that began since the last pass began on what that
	// pass aimed the click at.
	UnitAny* player = D2CLIENT_GetPlayerUnit();
	if (player && skillUse.Step(player->dwMode, player->dwGfxFrame >> 8) && aimedAtAlly)
		buffRound.Used(aimedAlly);

	// With MapClickTaken set the game has had its one click for this pass,
	// from the mouse, and would drop another.
	wasAiming = aiming;
	aiming = false;
	if (!*p_D2CLIENT_MapClickTaken && !KeyClick() && mouseCasts)
		AimHeldButton(leftCasts);

	// A pass with no click to aim is the end of a hold.
	if (!aiming) {
		aimedAtAlly = false;
		buffRound.Reset();
	}
}

void __declspec(naked) SkillKey_Interception()
{
	/*
	Stands in for a skill key's call to SelectHotkeySkill, which takes its slot
	in esi and keeps it.
	*/
	__asm
	{
		call D2CLIENT_SelectHotkeySkill_I
		pushad
		push esi
		call SkillKeyPressed
		popad
		ret
	}
}

void __declspec(naked) HeldClicks_Interception()
{
	__asm
	{
		call D2CLIENT_LoopBeforeClicks_I
		pushad
		call Tick
		popad
		ret
	}
}

void QuickCast::OnLoad() {
	LoadConfig();

	Settings::AddToggle(GetName(), Settings::Section::ControlsSkills, "Quick Cast Keys",
		"Quick cast with skill keys", &keys,
		"Pressing a skill's hotkey uses it right away at your cursor. Hold the key to keep "
		"using it. Left-button skills are used standing still.");
	Settings::AddToggle(GetName(), Settings::Section::ControlsSkills, "Quick Cast Mouse",
		"Quick cast with mouse buttons", &mouse,
		"Hold a mouse button to keep attacking. When your target dies, the next one under the "
		"cursor is attacked without another click.");
	Settings::AddBool(GetName(), Settings::Section::ControlsSkills, "Quick Cast Corpses",
		"Quick cast finds corpses", &corpses,
		"Skills that need a corpse, such as Corpse Explosion or Find Item, use the one "
		"nearest your cursor. Needs a quick cast option above.");
	Settings::AddBool(GetName(), Settings::Section::ControlsSkills, "Quick Cast Allies",
		"Quick cast Enchant on allies", &allies,
		"Hold Enchant to cast it on yourself and nearby allies in turn, starting with those "
		"who don't have it. Needs a quick cast option above.");
}

void QuickCast::OnUnload() {
	loopPatch->Remove();
	for (Patch* patch : SkillKeyPatches())
		patch->Remove();
}

void QuickCast::LoadConfig() {
	BH::config->ReadToggle("Quick Cast Keys", "None", false, keys);
	BH::config->ReadToggle("Quick Cast Mouse", "None", false, mouse);
	BH::config->ReadBoolean("Quick Cast Corpses", corpses);
	BH::config->ReadBoolean("Quick Cast Allies", allies);
}

void QuickCast::OnSettingsChanged(const vector<string>& changed) {
	Apply();
}

void QuickCast::Apply() {
	mouseCasts = mouse.state;
	findsCorpses = corpses;
	buffsAllies = allies;

	for (Patch* patch : SkillKeyPatches()) {
		if (keys.state)
			patch->Install();
		else
			patch->Remove();
	}
	if (!keys.state) {
		// Nothing is left to let go of a click a skill key was holding.
		if (D2CLIENT_GetPlayerUnit())
			EndCast();
		else
			hold.Reset();
	}

	if (keys.state || mouse.state)
		loopPatch->Install();
	else
		loopPatch->Remove();
}

void QuickCast::OnGameJoin() {
	joined = true;
}

void QuickCast::OnKey(bool up, BYTE key, LPARAM lParam, bool* block) {
	if (key == 0)
		return;

	Toggle* toggle = key == keys.toggle ? &keys : key == mouse.toggle ? &mouse : NULL;
	if (!toggle)
		return;

	*block = true;
	// Only the flip: the settings poll on the game loop notices it and installs
	// or removes the patches from there.
	if (up)
		toggle->state = !toggle->state;
}
