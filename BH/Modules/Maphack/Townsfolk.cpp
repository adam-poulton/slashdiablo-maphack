#include "Townsfolk.h"
#include "../../BH.h"
#include "../../D2Ptrs.h"
#include "../../Drawing.h"
#include "../../Patch.h"
#include "../Forge/ForgeFile.h"
#include "../Settings/SettingsRegistry.h"
#include "../Tracking/HudStyle.h"

using namespace TownsfolkMarks;

// The "townsfolk" section of the Forge's file.
static const char* const Tab = "townsfolk";
static const char* const EveryoneId = "all";
static const char* const PeopleField = "people";

// What the small automap moves a marker by from the point the game gives for it
// (D2Client 0x5F1CA). A name is not moved.
static const int MiniMapShiftX = -1;
static const int MiniMapShiftY = 5;

// Whose drawing the patch calls on, NULL while nobody's.
static Townsfolk* drawing = NULL;

static int __fastcall DrawUnit(UnitAny* unit, int x, int y) {
	return drawing && drawing->Draw(unit, x, y) ? 1 : 0;
}

// Reached where the game has worked out the point it marks a unit at, with the unit
// in esi, the point in edi and ebx, and the colour on the stack. A unit BH draws
// skips the game's X and name; for any other, the two instructions the jump is
// written over are run, and the game goes on.
static void __declspec(naked) MarkUnit_Interception() {
	__asm {
		mov ecx, esi
		mov edx, edi
		push ebx
		call DrawUnit
		test eax, eax
		jnz skip
		mov edx, dword ptr [esp + 0x10]
		push edx
		jmp D2CLIENT_AutomapMarkUnit_I
		skip:
		jmp D2CLIENT_AutomapUnitDone_I
	}
}

static Patch* markUnitPatch = new Patch(Jump, D2CLIENT, { 0x61B40, 0 }, (int)MarkUnit_Interception, 5);

Townsfolk::Townsfolk() : people(std::vector<Change>(TownsfolkMarks::People().size())),
		drawn(TownsfolkMarks::People().size()), drawnRevision(0) {
}

void Townsfolk::ReadConfig() {
	const Mark game;
	ForgeStore& forge = BH::forge->GetStore();
	forge.BindStyle(Tab, EveryoneId, &everyone.style, game.style);
	forge.BindFlag(Tab, EveryoneId, "name", &everyone.named, game.named);
	std::vector<std::string> colors = HudStyle::ColorNames();
	for (std::string& color : colors)
		color = ForgeCodec::Lower(color);
	forge.BindNamed(Tab, EveryoneId, "nameColor", &everyone.nameColor, colors, game.nameColor);
	forge.BindValue(Tab, PeopleField,
		[this]() { return people.Json(); },
		[this](const std::string* stored) {
			if (!stored || !people.SetJson(*stored))
				people.Set(std::vector<Change>(TownsfolkMarks::People().size()));
		},
		[this]() { return people.Json() == ToJson(std::vector<Change>()); });
}

// The name's settings have no parent, so that the panel lays them out itself with
// the rest of what a name is drawn as.
void Townsfolk::Register(const std::string& owner) {
	const std::string key = std::string(Tab) + "." + EveryoneId;
	Settings::AddMapIcon(owner, Settings::Section::ForgeTownsfolk, key, "All townsfolk",
		&everyone.style, MapIconOptions(UnitMarks::Icons(), true, true),
		"Everyone you can talk to, in town or out.");
	Settings::AddBool(owner, Settings::Section::ForgeTownsfolk, key + ".name", "Show name",
		&everyone.named, "Shows their names on the automap.");
	Settings::AddEnum(owner, Settings::Section::ForgeTownsfolk, key + ".nameColor", "Name color",
		&everyone.nameColor, HudStyle::ColorNames(), "Color of their names.", "",
		HudStyle::OptionColors());
	Settings::AddRecord(owner, Settings::Section::ForgeTownsfolk,
		std::string(Tab) + "." + PeopleField, "People",
		[this]() { return people.Json(); },
		[this](const std::string& text) { people.SetJson(text); });
}

void Townsfolk::Install() {
	drawing = this;
	markUnitPatch->Install();
}

void Townsfolk::Remove() {
	markUnitPatch->Remove();
	drawing = NULL;
}

bool Townsfolk::NamesShown() {
	return *p_D2CLIENT_AutomapShowNames != 0;
}

bool Townsfolk::Draw(UnitAny* unit, int x, int y) {
	if (!unit || unit->dwType != UNIT_MONSTER || !unit->pMonsterData ||
			!unit->pMonsterData->pMonStatsTxt ||
			!unit->pMonsterData->pMonStatsTxt->dwFlags.bInteract)
		return false;

	const unsigned int revision = BH::forge->GetStore().Revision();
	if (drawnRevision != revision) {
		drawnRevision = revision;
		drawnEveryone = everyone;
		drawn = people.Get();
	}
	const int person = PersonOf(unit->dwTxtFileNo);
	const Mark mark = person >= 0 ? drawn[person].Over(drawnEveryone) : drawnEveryone;

	POINT at = { x, y };
	if (D2CLIENT_GetAutomapSize()) {
		at.x += MiniMapShiftX;
		at.y += MiniMapShiftY;
	}
	POINT from = at;
	UnitAny* player = D2CLIENT_GetPlayerUnit();
	if (mark.style.line && player)
		Drawing::Hook::ScreenToAutomap(&from, D2CLIENT_GetUnitX(player), D2CLIENT_GetUnitY(player));
	UnitMarks::Draw(mark.style, at.x, at.y, from.x, from.y);

	if (mark.named && NamesShown()) {
		const wchar_t* name = D2CLIENT_GetUnitName(unit);
		const DWORD font = D2WIN_SetTextSize(NameFont);
		D2WIN_DrawText(name, x - D2WIN_GetTextWidth(name) / 2,
			y - NameRise(mark.style), HudStyle::ColorOf(mark.nameColor), 0);
		D2WIN_SetTextSize(font);
	}
	return true;
}
