/* Maphack Module
 *
 */
#include "../../D2Ptrs.h"
#include "../../D2Helpers.h"
#include "../../D2Stubs.h"
#include "../../D2Intercepts.h"
#include "Maphack.h"
#include "../Settings/SettingsRegistry.h"
#include "../Window/WindowModule.h"
#include "../Forge/ForgeFile.h"
#include "../../BH.h"
#include "../../Drawing.h"
#include "../Item/ItemDisplay.h"
#include "../Item/ItemFactsLive.h"
#include "../Item/Item.h"
#include "../../AsyncDrawBuffer.h"
#include "../ScreenInfo/ScreenInfo.h"
#include "../Session/Session.h"
#include "RoomFrontier.h"
#include "MissileKind.h"
#include "DarkLava.h"
#include "LoadingScreen.h"
#include "TownReveal.h"
#include "../Settings/SettingsSet.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>

#pragma optimize( "", off)

using namespace Drawing;

static const char* const RevealAheadKey = "Reveal At Game Start";
static const char* const SkipLoadingOnJoinKey = "Skip Loading Screen On Join";
static bool skipLoadingOnJoin = true;

Patch* weatherPatch = new Patch(Jump, D2COMMON, { 0x6CC56, 0x30C36 }, (int)Weather_Interception, 5);
Patch* lightingPatch = new Patch(Call, D2CLIENT, { 0xA9A37, 0x233A7 }, (int)Lighting_Interception, 6);
Patch* infraPatch = new Patch(Call, D2CLIENT, { 0x66623, 0xB4A23 }, (int)Infravision_Interception, 7);
Patch* shakePatch = new Patch(Call, D2CLIENT, { 0x442A2, 0x452F2 }, (int)Shake_Interception, 5);
Patch* diabloDeadMessage = new Patch((PatchType)0x68, D2CLIENT, { 0x52E84, 0x693B4 }, (int)0x14, 5);

Patch* monsterNamePatch = new Patch(Call, D2WIN, { 0x13550, 0x140E0 }, (int)HoverObject_Interception, 5);
Patch* cpuPatch = new Patch(NOP, D2CLIENT, { 0x3CB7C, 0x2770C }, 0, 9);
Patch* fpsPatch = new Patch(NOP, D2CLIENT, { 0x44E51, 0x45EA1 }, 0, 8);

Patch* skipNpcMessages1 = new Patch(Call, D2CLIENT, { 0x4BB07, 0x7EB87 }, (int)NPCQuestMessageStartPatch_ASM, 6);
Patch* skipNpcMessages2 = new Patch(Call, D2CLIENT, { 0x48BD6, 0x7B4C6 }, (int)NPCQuestMessageEndPatch1_ASM, 8);
Patch* skipNpcMessages3 = new Patch(Call, D2CLIENT, { 0x4819F, 0x7A9CF }, (int)NPCQuestMessageEndPatch2_ASM, 5);
Patch* skipNpcMessages4 = new Patch(Call, D2CLIENT, { 0x7E9B7, 0x77737 }, (int)NPCMessageLoopPatch_ASM, 6);


// D2Client computes the automap origin at D2CLIENT+0x60C40, called from the automap
// draw at D2CLIENT+0x626A3 before any terrain is blitted:
//
//   lea ecx, [eax+ecx+0x28]   ; Offset.x = viewportX + playerX/divisor - width/2  + 0x28
//   lea eax, [edx+esi+0x0F]   ; Offset.y = viewportY + playerY/divisor - height/2 + 0x0F
//
// The width/height terms track the live resolution globals, but the +0x28/+0x0F centering constants are hardcoded.
// Patching the two disp8 bytes moves the origin, which shifts the native terrain and every icon
// drawn through Hook::ScreenToAutomap (which subtracts the same Offset) together.
static Offsets automapOriginXDisp = { 0x60D39, 0 };  // 1.13d offsets not mapped
static Offsets automapOriginYDisp = { 0x60D3D, 0 };
static const int automapOriginXBase = 0x28;
static const int automapOriginYBase = 0x0F;

static BOOL fSkipMessageReq = 0;
static DWORD mSkipMessageTimer = 0;
static DWORD mSkipQuestMessage = 1;

// How many frames the automap drawing is reused before it is worked out again.
// The floor is one: the drawing is the whole automap, and redrawing it every
// frame costs more than anything it can show is worth. The ceiling is where the
// monsters on it visibly lag behind where they are.
#define MIN_MINIMAP_GHOST		1
#define MAX_MINIMAP_GHOST		10
#define STEP_MINIMAP_GHOST		1
#define DEFAULT_MINIMAP_GHOST	5

DrawDirective automapDraw(true, DEFAULT_MINIMAP_GHOST);

// Each kind of chest marker, in ChestKind order: what it is kept as in the
// "chests" section of the Forge's file, and what it is called and said to be on
// the Clickables tab, where it is styled.
static const char* const ChestTab = "chests";
static const struct {
	const char* id;
	const char* label;
	const char* help;
} ChestMarkers[ChestKind::KindCount] = {
	{ "chest", "Regular chests", "Chests that open with a click." },
	{ "locked", "Locked chests", "Chests that need a key." },
	{ "super", "Super chests", "Lower Kurast's hut chests, and if chosen, every other super chest and sparkly chest." },
	{ "container", "Containers", "Whatever is opened for loot that is not a chest: barrels, urns, jars, baskets, caskets, corpses, racks and stashes." },
	{ "trapped", "Trapped", "Anything trapped, and exploding barrels." },
};

// Where super chests are marked, in ChestKind::SuperScope order: as the file
// writes it, and as the Forge offers it.
static const std::vector<std::string> SuperChestScopeNames = { "lower kurast", "every area" };
static const std::vector<std::string> SuperChestScopeLabels = { "Lower Kurast", "Every area" };

// What a chest marker is registered as, which is what the settings that hang off
// it name as their parent.
static std::string ChestMarkerKey(ChestKind::Kind kind) {
	return std::string(ChestTab) + "." + ChestMarkers[kind].id;
}

// Chests as they have always been marked, a 2x2 white square with no border, and
// super chests as Lower Kurast's were: the game's own sprite, and the line LK
// Chest Lines drew in its colour, 0 having been no line.
static MapIconStyle DefaultChestStyle(ChestKind::Kind kind, int lkLinesColor) {
	MapIconStyle style;
	if (kind == ChestKind::SuperChest) {
		style.icon = MapIcon::Chest;
		style.line = lkLinesColor > 0;
		style.lineColor = lkLinesColor > 0 ? (unsigned int)lkLinesColor : 105;
	}
	return style;
}

// Every icon, the game's super chest sprite included, for every kind: one list
// for all of them keeps each editor the same as the rest.
static std::vector<MapIcon::Icon> ChestIcons() {
	std::vector<MapIcon::Icon> icons;
	for (int icon = 0; icon < MapIcon::IconCount; icon++)
		icons.push_back((MapIcon::Icon)icon);
	return icons;
}

// The "shrines" section of the Forge's file, and the marks in it.
static const char* const ShrineTab = "shrines";
static const char* const ShrineMarksField = "marked";

// Each marker a monster starts from, in MonsterMarks::Rank order: what it is kept
// as in the "monsters" section of the Forge's file, and what it is called and said
// to be on the Monsters tab, where it is styled.
static const char* const MonsterTab = "monsters";
static const struct {
	const char* id;
	const char* label;
	const char* help;
} MonsterMarkers[MonsterMarks::RankCount] = {
	{ "normal", "Normal", "Monsters that are not a champion, a boss or a boss's minion." },
	{ "minion", "Minion", "The monsters a boss leads." },
	{ "champion", "Champion", "Champions of every kind." },
	{ "boss", "Boss", "Unique monsters, the super uniques among them." },
};

static std::string MonsterMarkerKey(MonsterMarks::Rank rank) {
	return std::string(MonsterTab) + "." + MonsterMarkers[rank].id;
}

// A setting's entries whose bracketed key is a number, as (key, value), in the
// order of their keys. Its other entries are named ones, read elsewhere.
static std::vector<std::pair<unsigned int, unsigned int>> NumberedEntries(
		const std::map<string, string>& entries) {
	std::vector<std::pair<unsigned int, unsigned int>> numbered;
	for (const std::pair<const string, string>& entry : entries) {
		int id = -1;
		stringstream ss(entry.first);
		if ((ss >> id).fail() || id < 0)
			continue;
		numbered.push_back({ (unsigned int)id, (unsigned int)StringToNumber(entry.second) });
	}
	std::sort(numbered.begin(), numbered.end());
	return numbered;
}

static void DrawMarker(const MapIconStyle& style, int x, int y, POINT player) {
	if (style.line) {
		POINT at;
		Hook::ScreenToAutomap(&at, x, y);
		Linehook::Draw(player.x, player.y, at.x, at.y, style.lineColor, style.lineOpacity);
	}
	MapIcon::DrawAt(style.Icon(), style.size, x, y, style.Look());
}

// How near a chest's preset, in subtiles, a live chest has to be to be that
// chest. They stand where the preset put them.
#define CHEST_PRESET_REACH		1

// The rows of objects.txt. A preset object past them is a placeholder the game
// turns into an object as the room is populated (D2Game 0x2F3A0 refuses one as an
// object itself), so it has no row to look up.
#define OBJECT_TXT_ROWS			573

// The resistance a monster needs before its automap dot is marked as resisting.
// Immunities are marked at 100 whatever this says, so anything above 100 leaves
// the immunity letters and nothing else, which is what this asks for.
#define DEFAULT_MONSTER_RESISTANCE_THRESHOLD 1000

// How close a party member has to be to a monster's death to be given a share of
// its experience, in subtiles. The game compares the squared distance between the
// two against 0x1900, which is 80 squared; 80 subtiles is roughly two screens at
// the resolution the game was written for.
#define EXPERIENCE_RANGE_SUBTILES 80

#define DEFAULT_EXPERIENCE_RANGE_COLOR 0x84

// Whose a missile is, as the "Missile Color" and "Missile Opacity" settings name
// it in brackets.
static const char* const MissileRelations[] = { "Player", "Neutral", "Party", "Hostile" };

// The size of a row and where CollideType is in it, as D2Common compiles
// missiles.txt (0x7E199 and 0x7DE6F).
static_assert(sizeof(MissilesTxt) == 0x1A4 && offsetof(MissilesTxt, nCollideType) == 0x183,
	"MissilesTxt does not match the compiled table");

// Whether a missile unit is spent, by its flags and its row of missiles.txt. A
// unit the table has no row for is taken to be a missile in flight.
static bool IsSpentMissile(const UnitAny* unit) {
	const sgptDataTable* tables = *p_D2COMMON_sgptDataTable;
	if (!tables || !tables->pMissilesTxt || unit->dwTxtFileNo >= tables->dwMissilesRecs)
		return false;
	return MissileKind::IsSpent((unit->dwFlags & UNITFLAG_DEAD) != 0,
		tables->pMissilesTxt[unit->dwTxtFileNo].nCollideType);
}

// The ring is taken as points on a circle in world space and projected one at a
// time, so it carries the automap's isometric squash at either zoom. It is drawn
// broken rather than solid to keep it apart from the level's own walls, and the
// dash period divides the segment count so the pattern closes where it began.
static void DrawExperienceRange(int centerX, int centerY, unsigned int color,
		unsigned int opacity) {
	const double pi = 3.14159265358979323846;
	const int segments = 72;
	const int dashPeriod = 6, dashLength = 4;
	const double step = 2 * pi / segments;

	for (int i = 0; i < segments; i++) {
		if (i % dashPeriod >= dashLength)
			continue;
		POINT from, to;
		Drawing::Hook::ScreenToAutomapPrecise(&from,
			centerX + EXPERIENCE_RANGE_SUBTILES * cos(step * i),
			centerY + EXPERIENCE_RANGE_SUBTILES * sin(step * i));
		Drawing::Hook::ScreenToAutomapPrecise(&to,
			centerX + EXPERIENCE_RANGE_SUBTILES * cos(step * (i + 1)),
			centerY + EXPERIENCE_RANGE_SUBTILES * sin(step * (i + 1)));
		Drawing::Linehook::Draw(from.x, from.y, to.x, to.y, color, opacity);
	}
}

#define DEFAULT_ROOM_FRONTIER_COLOR 0xCB

// Broken for the same reason as the experience ring, and in about the same rhythm.
// Each edge is cut into a whole number of dashes that start and end on its
// corners, so where two edges meet the corner is drawn rather than left open.
static void DrawRoomFrontier(const std::vector<RoomFrontier::Edge>& edges, unsigned int color,
		unsigned int opacity) {
	const double targetDash = 6, targetGap = 3;

	for (const RoomFrontier::Edge& edge : edges) {
		double dx = edge.x2 - edge.x1, dy = edge.y2 - edge.y1;
		double length = dx + dy;
		int dashes = (std::max)(1, (int)lround((length + targetGap) / (targetDash + targetGap)));
		// In thirds of a dash and its gap, so the two stay at two to one: the edge
		// is dashes whole periods less the gap after the last.
		double third = 1.0 / (3 * dashes - 1);
		for (int i = 0; i < dashes; i++) {
			double from = 3 * i * third, to = (3 * i + 2) * third;
			POINT a, b;
			Drawing::Hook::ScreenToAutomapPrecise(&a, edge.x1 + dx * from, edge.y1 + dy * from);
			Drawing::Hook::ScreenToAutomapPrecise(&b, edge.x1 + dx * to, edge.y1 + dy * to);
			Drawing::Linehook::Draw(a.x, a.y, b.x, b.y, color, opacity);
		}
	}
}

// Rooms are placed in tiles; everything drawn on the automap is placed in subtiles.
static RoomFrontier::Rect RoomExtent(const Room2* room) {
	return RoomFrontier::Rect{ (int)room->dwPosX * 5, (int)room->dwPosY * 5,
		(int)room->dwSizeX * 5, (int)room->dwSizeY * 5 };
}

// The server sends the units of the room the player stands in and of the rooms
// near it, and takes back the rest as the player moves on. The client keeps the
// rooms it has been sent for a while after that, so the act's room list runs
// past the active ones and is no guide to where units can be.
//
// The inactive rooms the frontier can lie against are the neighbours of active
// ones, cached or not, which spares walking every room the act has revealed.
static std::vector<RoomFrontier::Edge> TraceRoomFrontier(Room1* playerRoom) {
	std::unordered_set<const Room2*> active;
	std::vector<RoomFrontier::Rect> activeRects, inactiveRects;
	auto addActive = [&](Room1* room1) {
		if (room1 && room1->pRoom2 && active.insert(room1->pRoom2).second)
			activeRects.push_back(RoomExtent(room1->pRoom2));
	};
	addActive(playerRoom);
	for (DWORD i = 0; i < playerRoom->dwRoomsNear; i++)
		addActive(playerRoom->pRoomsNear[i]);

	std::unordered_set<const Room2*> inactive;
	for (const Room2* room2 : active) {
		for (DWORD i = 0; i < room2->dwRoomsNear; i++) {
			Room2* neighbour = room2->pRoom2Near[i];
			if (neighbour && !active.count(neighbour) && inactive.insert(neighbour).second)
				inactiveRects.push_back(RoomExtent(neighbour));
		}
	}
	return RoomFrontier::Trace(activeRects, inactiveRects);
}

Maphack::Maphack() : Module("Maphack") {
	revealType = MaphackRevealAct;
	ResetRevealed();
	betweenGames = true;
	missileColors["Player"] = 0x97;
	missileColors["Neutral"] = 0x0A;
	missileColors["Party"] = 0x84;
	missileColors["Hostile"] = 0x5B;
	for (const char* relation : MissileRelations)
		missileOpacities[relation] = Opacity::Full;
	monsterColors["Normal"] = 0x5B;
	monsterColors["Minion"] = 0x60;
	monsterColors["Champion"] = 0x91;
	monsterColors["Boss"] = 0x84;

	monsterResistanceThreshold = DEFAULT_MONSTER_RESISTANCE_THRESHOLD;
	lkLinesColor = 105;
	superChestScope = ChestKind::LowerKurastOnly;
	forgetOpenedAnchors = false;
	drawnSuperChestScope = superChestScope;
	drawnForgeRevision = 0;
	experienceRangeColor = DEFAULT_EXPERIENCE_RANGE_COLOR;
	experienceRangeOpacity = Opacity::Full;
	roomFrontierColor = DEFAULT_ROOM_FRONTIER_COLOR;
	roomFrontierOpacity = Opacity::Full;

	automapOffsetX = 0;
	automapOffsetY = 0;
	automapOriginPatched = false;

	ReadConfig();
}

void Maphack::LoadConfig() {
	ReadConfig();
}

void Maphack::ReadMonsterMarks() {
	legacyMonsterColors.clear();
	legacySuperUniqueColors.clear();
	legacyMonsterLines.clear();
	legacyMonsterHides.clear();
	BH::config->ReadAssoc("Monster Color", monsterColors);
	BH::config->ReadAssoc("Monster Color", legacyMonsterColors);
	BH::config->ReadAssoc("Super Unique Color", legacySuperUniqueColors);
	BH::config->ReadAssoc("Monster Line", legacyMonsterLines);
	BH::config->ReadAssoc("Monster Hide", legacyMonsterHides);

	MonsterMarks::Legacy legacy;
	legacy.monsterColors = NumberedEntries(legacyMonsterColors);
	legacy.superUniqueColors = NumberedEntries(legacySuperUniqueColors);
	legacy.monsterLines = NumberedEntries(legacyMonsterLines);
	for (const std::pair<unsigned int, unsigned int>& hidden : NumberedEntries(legacyMonsterHides))
		legacy.hidden.push_back(hidden.first);
	std::vector<std::pair<std::string, std::string>> listed;
	BH::config->ReadMapList("Enhancement Color", listed);
	for (const std::pair<std::string, std::string>& entry : listed)
		legacy.enhancementColors.push_back({ (unsigned int)StringToNumber(entry.first),
			(unsigned int)StringToNumber(entry.second) });
	listed.clear();
	BH::config->ReadMapList("Aura Color", listed);
	for (const std::pair<std::string, std::string>& entry : listed)
		legacy.auraColors.push_back({ (unsigned int)StringToNumber(entry.first),
			(unsigned int)StringToNumber(entry.second) });
	legacyMonsterRules = MonsterMarks::FromLegacy(legacy);

	const unsigned int colors[MonsterMarks::RankCount] = {
		monsterColors["Normal"], monsterColors["Minion"], monsterColors["Champion"],
		monsterColors["Boss"],
	};
	ForgeStore& forge = BH::forge->GetStore();
	for (int rank = 0; rank < MonsterMarks::RankCount; rank++)
		forge.BindStyle(MonsterTab, MonsterMarkers[rank].id, &monsterStyles[rank],
			UnitMarks::CrossStyle(colors[rank] % MapIcon::PaletteSize));
	// The file's rules, or with none there, or none that can be read, the
	// ones BH starts with: the Cow King's herd, and what the old settings amount
	// to.
	forge.BindValue(MonsterTab, "rules",
		[this]() { return monsterRules.Json(); },
		[this](const std::string* stored) {
			if (!stored || !monsterRules.SetJson(*stored))
				monsterRules.Set(legacyMonsterRules);
		},
		[this]() { return monsterRules.Json() == MonsterMarks::ToJson(legacyMonsterRules); });
}

void Maphack::ReadConfig() {
	BH::config->ReadInt("Reveal Mode", revealType, MaphackRevealAct);
	BH::config->ReadString(RevealAheadKey, revealAhead);
	BH::config->ReadInt("Show Monster Resistance", monsterResistanceThreshold,
		DEFAULT_MONSTER_RESISTANCE_THRESHOLD);
	BH::config->ReadInt("LK Chest Lines", lkLinesColor, 105);
	ForgeStore& forge = BH::forge->GetStore();
	for (int kind = 0; kind < ChestKind::KindCount; kind++)
		forge.BindStyle(ChestTab, ChestMarkers[kind].id, &chestStyles[kind],
			DefaultChestStyle((ChestKind::Kind)kind, lkLinesColor));
	forge.BindNamed(ChestTab, ChestMarkers[ChestKind::SuperChest].id, "scope",
		&superChestScope, SuperChestScopeNames, ChestKind::LowerKurastOnly);
	forge.BindValue(ShrineTab, ShrineMarksField,
		[this]() { return shrineMarks.Json(); },
		[this](const std::string* stored) {
			if (!stored || !shrineMarks.SetJson(*stored))
				shrineMarks.Set(std::vector<ShrineMarks::Mark>());
		},
		[this]() {
			return shrineMarks.Json() == ShrineMarks::ToJson(std::vector<ShrineMarks::Mark>());
		});

	BH::config->ReadAssoc("Missile Color", missileColors);
	// Read one by one rather than as a list, so each is written back when it
	// changes whether or not the file had a line for it.
	for (const char* relation : MissileRelations) {
		unsigned int& opacity = missileOpacities[relation];
		BH::config->ReadInt(std::string("Missile Opacity[") + relation + "]", opacity,
			Opacity::Full);
		opacity = Opacity::Snap(opacity, Opacity::Quarters);
	}
	ReadMonsterMarks();
	townsfolk.ReadConfig();

	TextColorMap["\377c0"] = 0x20;  // white
	TextColorMap["\377c1"] = 0x0A;  // red
	TextColorMap["\377c2"] = 0x84;  // green
	TextColorMap["\377c3"] = 0x97;  // blue
	TextColorMap["\377c4"] = 0x0D;  // gold
	TextColorMap["\377c5"] = 0xD0;  // gray
	TextColorMap["\377c6"] = 0x00;  // black
	TextColorMap["\377c7"] = 0x5A;  // tan
	TextColorMap["\377c8"] = 0x60;  // orange
	TextColorMap["\377c9"] = 0x0C;  // yellow
	TextColorMap["\377c;"] = 0x9B;  // purple
	TextColorMap["\377c:"] = 0x76;  // dark green
	TextColorMap["\377c\x06"] = 0x66; // coral
	TextColorMap["\377c\x07"] = 0x82; // sage
	TextColorMap["\377c\x09"] = 0xCB; // teal
	TextColorMap["\377c\x0C"] = 0xD6; // light gray

	BH::config->ReadToggle("Reveal Map", "None", true, Toggles["Auto Reveal"]);
	BH::config->ReadToggle("Show Monsters", "None", true, Toggles["Show Monsters"]);
	BH::config->ReadToggle("Show Missiles", "None", true, Toggles["Show Missiles"]);
	BH::config->ReadToggle("Show Chests", "None", true, Toggles["Show Chests"]);
	BH::config->ReadToggle(ShrineMarks::CustomizeSetting, "None", true,
		Toggles[ShrineMarks::CustomizeSetting]);
	BH::config->ReadToggle("Force Light Radius", "None", true, Toggles["Force Light Radius"]);
	BH::config->ReadToggle("Remove Weather", "None", true, Toggles["Remove Weather"]);
	BH::config->ReadToggle("Infravision", "None", true, Toggles["Infravision"]);
	BH::config->ReadToggle("Remove Shake", "None", false, Toggles["Remove Shake"]);
	BH::config->ReadToggle("Dark Lava", "None", false, Toggles["Dark Lava"]);
	BH::config->ReadToggle("Skip Loading Screen", "None", true, Toggles["Skip Loading Screen"]);
	skipLoadingOnJoin = true;
	BH::config->ReadBoolean(SkipLoadingOnJoinKey, skipLoadingOnJoin);
	BH::config->ReadToggle("Display Level Names", "None", true, Toggles["Display Level Names"]);
	BH::config->ReadToggle("Monster Resistances", "None", true, Toggles["Monster Resistances"]);
	BH::config->ReadToggle("Monster Enchantments", "None", true, Toggles["Monster Enchantments"]);
	BH::config->ReadToggle("Monster Curses", "None", true, Toggles["Monster Curses"]);
	BH::config->ReadToggle("Apply CPU Patch", "None", true, Toggles["Apply CPU Patch"]);
	BH::config->ReadToggle("Apply FPS Patch", "None", true, Toggles["Apply FPS Patch"]);
	BH::config->ReadToggle("Show Automap On Join", "None", false, Toggles["Show Automap On Join"]);
	BH::config->ReadToggle("Skip NPC Quest Messages", "None", true, Toggles["Skip NPC Quest Messages"]);

	BH::config->ReadToggle("Show Normal Monsters", "None", true, Toggles["Show Normal Monsters"]);
	BH::config->ReadToggle("Show Experience Range", "None", false, Toggles["Show Experience Range"]);
	BH::config->ReadInt("Experience Range Color", experienceRangeColor,
		DEFAULT_EXPERIENCE_RANGE_COLOR);
	BH::config->ReadInt("Experience Range Opacity", experienceRangeOpacity, Opacity::Full);
	experienceRangeOpacity = Opacity::Snap(experienceRangeOpacity, Opacity::Smooth);
	BH::config->ReadToggle("Show Active Area Range", "None", false, Toggles["Show Active Area Range"]);
	BH::config->ReadInt("Active Area Range Color", roomFrontierColor,
		DEFAULT_ROOM_FRONTIER_COLOR);
	BH::config->ReadInt("Active Area Range Opacity", roomFrontierOpacity, Opacity::Full);
	roomFrontierOpacity = Opacity::Snap(roomFrontierOpacity, Opacity::Smooth);
	BH::config->ReadInt("Minimap Max Ghost", automapDraw.maxGhost,
		DEFAULT_MINIMAP_GHOST);

	// Zero is not a position on the rail. It reads as no number of frames having
	// been chosen, which the default answers; anything else is held to the range,
	// since the value is acted on every frame whether or not the settings window
	// is ever opened.
	if (automapDraw.maxGhost == 0)
		automapDraw.maxGhost = DEFAULT_MINIMAP_GHOST;
	if (automapDraw.maxGhost < MIN_MINIMAP_GHOST)
		automapDraw.maxGhost = MIN_MINIMAP_GHOST;
	if (automapDraw.maxGhost > MAX_MINIMAP_GHOST)
		automapDraw.maxGhost = MAX_MINIMAP_GHOST;

	BH::config->ReadInt("Automap Offset X", automapOffsetX, 0);
	BH::config->ReadInt("Automap Offset Y", automapOffsetY, 0);
	ApplyAutomapOriginPatch();
}

void Maphack::ApplyAutomapOriginPatch() {
	// Unset offsets are the common case and leave the client untouched.
	// Only a previously applied offset still needs the vanilla constants written back.
	if (!automapOffsetX && !automapOffsetY && !automapOriginPatched)
		return;

	int xDisp = *(&automapOriginXDisp._113c + D2Version::GetGameVersionID());
	int yDisp = *(&automapOriginYDisp._113c + D2Version::GetGameVersionID());

	if (!xDisp || !yDisp)
		return;

	int xAddr = Patch::GetDllOffset(D2CLIENT, xDisp);
	int yAddr = Patch::GetDllOffset(D2CLIENT, yDisp);
	if (!xAddr || !yAddr)
		return;

	// Confirm both sites hold the vanilla displacements before writing.
	// Checked once: after the first patch the bytes no longer match the base.
	static bool checked = false, sitesMatch = false;
	if (!checked) {
		checked = true;
		sitesMatch = *(BYTE*)xAddr == (BYTE)automapOriginXBase &&
		             *(BYTE*)yAddr == (BYTE)automapOriginYBase;
	}
	if (!sitesMatch) {
		if (D2CLIENT_GetPlayerUnit())
			PrintText(Red, "Automap Offset disabled: unexpected D2Client code at the automap origin.");
		return;
	}

	// Offset is subtracted in Hook::ScreenToAutomap, so a larger constant pushes the overlay left/up.
	// Negated to keep the config in screen space: +X right, +Y down.
	// Offsets of 0 leave the vanilla constants in place.
	int x = automapOriginXBase - automapOffsetX;
	int y = automapOriginYBase - automapOffsetY;
	if (x < -128 || x > 127 || y < -128 || y > 127)
		return;

	// Written as base - delta
	BYTE bytes[1];
	bytes[0] = (BYTE)(signed char)x;
	Patch::WriteBytes(xAddr, 1, bytes);
	bytes[0] = (BYTE)(signed char)y;
	Patch::WriteBytes(yAddr, 1, bytes);
	automapOriginPatched = automapOffsetX || automapOffsetY;
}

void Maphack::ResetRevealed() {
	revealed.Reset();
	revealedAhead = false;
	automapLevels.clear();
}

void Maphack::ResetPatches() {
	//Lighting Patch
	if (Toggles["Force Light Radius"].state)
		lightingPatch->Install();
	else
		lightingPatch->Remove();

	//Weather Patch
	if (Toggles["Remove Weather"].state)
		weatherPatch->Install();
	else
		weatherPatch->Remove();

	//Infravision Patch
	if (Toggles["Infravision"].state)
		infraPatch->Install();
	else
		infraPatch->Remove();
		//GameShake Patch
	if (Toggles["Remove Shake"].state)
		shakePatch->Install();
	else
		shakePatch->Remove();

	DarkLava::Apply(Toggles["Dark Lava"].state);
	LoadingScreen::Apply(Toggles["Skip Loading Screen"].state, skipLoadingOnJoin);
	TownReveal::Install();

	//Monster Health Bar Patch
	if (Toggles["Monster Resistances"].state)
		monsterNamePatch->Install();
	else
		monsterNamePatch->Remove();

	// patch for cpu-overutilization fix
	if (Toggles["Apply CPU Patch"].state)
		cpuPatch->Install();
	else
		cpuPatch->Remove();

	if (Toggles["Apply FPS Patch"].state)
		fpsPatch->Install();
	else
		fpsPatch->Remove();

	if (Toggles["Skip NPC Quest Messages"].state) {
		skipNpcMessages1->Install();
		skipNpcMessages2->Install();
		skipNpcMessages3->Install();
		skipNpcMessages4->Install();
	} else {
		skipNpcMessages1->Remove();
		skipNpcMessages2->Remove();
		skipNpcMessages3->Remove();
		skipNpcMessages4->Remove();
	}
}

void Maphack::OnLoad() {
	/*ResetRevealed();
	ReadConfig();
	ResetPatches();*/
	diabloDeadMessage->Install();
	townsfolk.Install();
	// In before the first game is joined, where the rest wait for the settings
	// to be gone through in a game.
	LoadingScreen::Apply(Toggles["Skip Loading Screen"].state, skipLoadingOnJoin);

	// Said rather than drawn. Where these land, how wide they are and what happens
	// when the window is resized is the settings window's business; this only says
	// what the settings are and which of them depend on which.
	Settings::AddToggle(GetName(), Settings::Section::AutomapReveal, "Reveal Map", "Auto reveal map",
		&Toggles["Auto Reveal"],
		"Reveals each area as you enter it, as far as the reveal mode allows.");
	Settings::AddEnum(GetName(), Settings::Section::AutomapReveal, "Reveal Mode", "Auto reveal mode", &revealType,
		{ "Game", "Act", "Level" },
		"Level reveals the area you are in. Act reveals the whole map you are on: a town "
		"with its wilderness, or a dungeon as you enter it. Game also reveals every act's "
		"town and wilderness when the game starts.");
	Settings::AddSet(GetName(), Settings::Section::AutomapReveal, RevealAheadKey, "Reveal at game start",
		&revealAhead, "None", std::vector<std::string>(), std::vector<unsigned int>(),
		"Areas to reveal when the game starts, not when you get there. Everything else is "
		"revealed as you enter it.");

	Settings::AddToggle(GetName(), Settings::Section::AutomapMonsters, "Show Monsters", "Show monsters",
		&Toggles["Show Monsters"],
		"Marks monsters on the automap. How each is marked is set in the Forge.");
	Settings::AddToggle(GetName(), Settings::Section::AutomapMonsters, "Monster Enchantments", "Enchantments",
		&Toggles["Monster Enchantments"],
		"Names the enchantments a champion or boss is carrying.", "Show Monsters");
	Settings::AddToggle(GetName(), Settings::Section::AutomapMonsters, "Monster Curses", "Cursed",
		&Toggles["Monster Curses"], "Shows monsters that are cursed, and may replace your shrine buff.",
		"Show Monsters");
	Settings::AddToggle(GetName(), Settings::Section::AutomapMonsters, "Monster Resistances", "Resistances",
		&Toggles["Monster Resistances"],
		"Shows what a monster resists or is immune to.", "Show Monsters");
	Settings::AddToggle(GetName(), Settings::Section::AutomapMonsters, "Show Normal Monsters", "Normal monsters",
		&Toggles["Show Normal Monsters"],
		"Marks ordinary monsters as well as the ones worth stopping for.",
		"Show Monsters");
	Settings::AddLink(GetName(), Settings::Section::AutomapMonsters, "Monster markers",
		"Open Forge", [] { WindowModule::OpenTool("Forge", "Monsters"); },
		"How each rank of monster is marked, and the rules for particular monsters, "
		"are set on the Monsters tab of the Forge.");

	Settings::AddToggle(GetName(), Settings::Section::AutomapRanges, "Show Experience Range", "Experience range",
		&Toggles["Show Experience Range"],
		"Rings your icon at the distance a monster's death has to be within for "
		"the party to share its experience.");
	Settings::AddColor(GetName(), Settings::Section::AutomapRanges, "Experience Range Color", "Range color",
		&experienceRangeColor, "", "Show Experience Range", MapIcon::Square,
		Settings::ColorOpacity(&experienceRangeOpacity, Opacity::Smooth));

	Settings::AddToggle(GetName(), Settings::Section::AutomapRanges, "Show Active Area Range", "Active area range",
		&Toggles["Show Active Area Range"],
		"Marks the active area on the map where monsters and items are known.");
	Settings::AddColor(GetName(), Settings::Section::AutomapRanges, "Active Area Range Color", "Range color",
		&roomFrontierColor, "", "Show Active Area Range", MapIcon::Square,
		Settings::ColorOpacity(&roomFrontierOpacity, Opacity::Smooth));

	Settings::AddToggle(GetName(), Settings::Section::AutomapMissiles, "Show Missiles", "Show missiles",
		&Toggles["Show Missiles"], "Marks missiles in flight on the automap.");
	Settings::AddToggle(GetName(), Settings::Section::AutomapObjects, "Show Chests", "Show chests",
		&Toggles["Show Chests"],
		"Marks chests and other containers. How each kind is marked is set in the "
		"Forge.");
	Settings::AddToggle(GetName(), Settings::Section::AutomapObjects, ShrineMarks::CustomizeSetting,
		"Customize shrines", &Toggles[ShrineMarks::CustomizeSetting],
		"Marks the shrines you choose with your own markers. Pick which ones in the "
		"Forge.");
	Settings::AddLink(GetName(), Settings::Section::AutomapObjects, "Chest and shrine markers",
		"Open Forge", [] { WindowModule::OpenTool("Forge", "Clickables"); },
		"How each kind of chest is marked, and which shrines have markers of their "
		"own, are set on the Clickables tab of the Forge.");
	Settings::AddToggle(GetName(), Settings::Section::AutomapReveal, "Display Level Names", "Level names",
		&Toggles["Display Level Names"], "Names each level on the automap.");
	Settings::AddToggle(GetName(), Settings::Section::AutomapReveal, "Show Automap On Join", "Show automap on join",
		&Toggles["Show Automap On Join"],
		"Opens the automap as you enter a game rather than waiting to be asked.");

	for (int kind = 0; kind < ChestKind::KindCount; kind++)
		Settings::AddMapIcon(GetName(), Settings::Section::ForgeClickables,
			ChestMarkerKey((ChestKind::Kind)kind), ChestMarkers[kind].label,
			&chestStyles[kind], MapIconOptions(ChestIcons(), true, true),
			ChestMarkers[kind].help, "Show Chests");
	Settings::AddEnum(GetName(), Settings::Section::ForgeClickables,
		ChestMarkerKey(ChestKind::SuperChest) + ".scope", "Marked in", &superChestScope,
		SuperChestScopeLabels, "", ChestMarkerKey(ChestKind::SuperChest));

	Settings::AddRecord(GetName(), Settings::Section::ForgeClickables,
		std::string(ShrineTab) + "." + ShrineMarksField, "Shrines",
		[this]() { return shrineMarks.Json(); },
		[this](const std::string& text) { shrineMarks.SetJson(text); },
		"", ShrineMarks::CustomizeSetting);

	Settings::AddSlider(GetName(), Settings::Section::AutomapPerformance, "Minimap Max Ghost",
		"Minimap ghost frames", &automapDraw.maxGhost,
		MIN_MINIMAP_GHOST, MAX_MINIMAP_GHOST, STEP_MINIMAP_GHOST, "",
		"How many frames the automap drawing is reused before it is worked out "
		"again. Higher costs less to draw and lets what is on the automap lag "
		"further behind where it actually is.");

	for (int rank = 0; rank < MonsterMarks::RankCount; rank++)
		Settings::AddMapIcon(GetName(), Settings::Section::ForgeMonsters,
			MonsterMarkerKey((MonsterMarks::Rank)rank), MonsterMarkers[rank].label,
			&monsterStyles[rank], MapIconOptions(UnitMarks::Icons(), true, true),
			MonsterMarkers[rank].help, "Show Monsters");
	Settings::AddRecord(GetName(), Settings::Section::ForgeMonsters,
		std::string(MonsterTab) + ".rules", "Rules",
		[this]() { return monsterRules.Json(); },
		[this](const std::string& text) { monsterRules.SetJson(text); },
		"", "Show Monsters");

	townsfolk.Register(GetName());

	for (const char* relation : MissileRelations)
		Settings::AddColor(GetName(), Settings::Section::AutomapMissiles,
			std::string("Missile Color: ") + relation, relation, &missileColors[relation], "",
			"Show Missiles", MapIcon::Square,
			Settings::ColorOpacity(&missileOpacities[relation], Opacity::Quarters));

	// The scene rather than the automap over it: these change what the game draws
	// whether the automap is open or not.
	Settings::AddToggle(GetName(), Settings::Section::ScreenScene, "Force Light Radius", "Light radius",
		&Toggles["Force Light Radius"],
		"Lights the whole screen instead of only what your character can see.");
	Settings::AddToggle(GetName(), Settings::Section::ScreenScene, "Infravision", "Infravision",
		&Toggles["Infravision"], "Lights monsters up as infravision does.");
	Settings::AddToggle(GetName(), Settings::Section::ScreenScene, "Remove Weather", "Remove weather",
		&Toggles["Remove Weather"], "Stops rain and snow being drawn.");
	Settings::AddToggle(GetName(), Settings::Section::ScreenScene, "Remove Shake", "Remove shake",
		&Toggles["Remove Shake"], "Stops the screen shaking.");
	Settings::AddToggle(GetName(), Settings::Section::ScreenScene, "Dark Lava", "Dark lava",
		&Toggles["Dark Lava"],
		"Draws the lava of the River of Flame and the Chaos Sanctuary black with a "
		"few embers, which is easier on the eyes.");
	Settings::AddToggle(GetName(), Settings::Section::ScreenScene, "Skip Loading Screen",
		"Skip loading screen between acts",
		&Toggles["Skip Loading Screen"],
		"Keeps the game on the screen while another act loads, instead of the "
		"loading screen.");
	Settings::AddBool(GetName(), Settings::Section::LobbyJoining, SkipLoadingOnJoinKey,
		"Skip loading screen on join", &skipLoadingOnJoin,
		"Joins a game without the loading screen, which makes the join quicker. "
		"A join slower than half a second still shows it.");

	Settings::AddToggle(GetName(), Settings::Section::VendorsNpcs, "Skip NPC Quest Messages", "Skip NPC quest messages",
		&Toggles["Skip NPC Quest Messages"],
		"Skips the speeches an NPC gives when a quest turns over.");

}

void Maphack::OnKey(bool up, BYTE key, LPARAM lParam, bool* block) {
	for (map<string,Toggle>::iterator it = Toggles.begin(); it != Toggles.end(); it++) {
		if (key == (*it).second.toggle) {
			*block = true;
			// Only the flip. Reinstalling the patches is left to the settings
			// poll on the game loop, which notices this the same way it notices
			// the settings window: doing it here would install a patch from the
			// input thread.
			if (up)
				(*it).second.state = !(*it).second.state;
			return;
		}
	}
	return;
}

void Maphack::OnUnload() {
	lightingPatch->Remove();
	weatherPatch->Remove();
	infraPatch->Remove();
	shakePatch->Remove();
	DarkLava::Unload();
	LoadingScreen::Unload();
	TownReveal::Unload();
	skipNpcMessages1->Remove();
	skipNpcMessages2->Remove();
	skipNpcMessages3->Remove();
	skipNpcMessages4->Remove();
	diabloDeadMessage->Remove();
	townsfolk.Remove();
}

void Maphack::OnOOGDraw() {
	LoadingScreen::OnFrame();
	ListMaps();
	if (!D2CLIENT_GetPlayerUnit())
		betweenGames = true;
}

static unsigned int LayerOfLevel(int level) {
	AutomapLayer2* layer = D2COMMON_GetLayer(level);
	return layer ? layer->nLayerNo : (unsigned int)-1;
}

void Maphack::OnLoop() {
	LoadingScreen::OnFrame();
	TownReveal::OnLoop();

	ListMaps();

	if (betweenGames) {
		betweenGames = false;
		ResetRevealed();
	}

	UnitAny* unit = D2CLIENT_GetPlayerUnit();
	if (!unit || !Toggles["Auto Reveal"].state)
		return;
	if (!unit->pAct || !unit->pPath || !unit->pPath->pRoom1 || !unit->pPath->pRoom1->pRoom2)
		return;
	Level* level = unit->pPath->pRoom1->pRoom2->pLevel;
	if (!level)
		return;

	if (!revealedAhead) {
		RevealAhead(level);
		revealedAhead = true;
	}

	if (revealType == MaphackRevealLevel) {
		RevealLevel(level);
		return;
	}

	// The act of the level and not of the unit, which is already in the new act
	// while it still stands in a level of the old one.
	int act = RevealPlan::ActOf(level->dwLevelNo);
	if (!act)
		return;
	unsigned int layer = LayerOfLevel(level->dwLevelNo);
	if (!revealed.LayerRevealed(layer))
		RevealLayers(act, std::vector<unsigned int>(1, layer));
}

// The maps a player can have revealed as a game starts, offered once the game's
// level table is in, which it need not be when the setting is registered.
void Maphack::ListMaps() {
	if (!maps.empty() || !D2COMMON_GetLayer(RevealPlan::FirstLevel(1)))
		return;

	std::vector<RevealPlan::LevelFact> levels;
	for (int level = 1; level < RevealPlan::LevelLimit; level++) {
		LevelText* text = D2COMMON_GetLevelText(level);
		AutomapLayer2* layer = D2COMMON_GetLayer(level);
		if (!text || !layer)
			continue;
		char* name = UnicodeToAnsi(text->wName);
		RevealPlan::LevelFact fact = { level, layer->nLayerNo, name };
		delete[] name;
		levels.push_back(fact);
	}
	maps = RevealPlan::Maps(levels);

	std::vector<std::string> names;
	std::vector<unsigned int> values;
	for (const RevealPlan::Map& map : maps) {
		names.push_back(map.name);
		values.push_back((unsigned int)map.level);
	}
	Settings::SetChoices(GetName(), RevealAheadKey, names, values);
}

// A level's presets say where its super chests and sparkly chests are for the
// whole level, where a live chest is known only once its room is.
std::vector<SuperChestAnchor> Maphack::FindSuperChestAnchors(Level* level) {
	std::vector<SuperChestAnchor> anchors;
	bool lowerKurast = level->dwLevelNo == MAP_A3_LOWER_KURAST;
	bool everywhere = drawnSuperChestScope == ChestKind::Everywhere;
	if (!lowerKurast && !everywhere)
		return anchors;
	for (Room2* room = level->pRoom2First; room; room = room->pRoom2Next) {
		for (PresetUnit* preset = room->pPreset; preset; preset = preset->pPresetNext) {
			if (preset->dwType != UNIT_OBJECT)
				continue;
			ChestKind::Point at = { (int)(preset->dwPosX + room->dwPosX * 5),
				(int)(preset->dwPosY + room->dwPosY * 5) };
			if (preset->dwTxtFileNo == ChestKind::SuperChestPreset) {
				anchors.push_back(SuperChestAnchor{ at, false, false });
				continue;
			}
			if (!everywhere || preset->dwTxtFileNo >= OBJECT_TXT_ROWS)
				continue;
			ObjectTxt* txt = D2COMMON_GetObjectTxt(preset->dwTxtFileNo);
			if (txt && txt->nInitFn == ChestKind::InitSparklyChest)
				anchors.push_back(SuperChestAnchor{ at, false, false });
		}
	}
	return anchors;
}

Act* lastAct = NULL;

void Maphack::OnDraw() {
	UnitAny* player = D2CLIENT_GetPlayerUnit();

	if (!player || !player->pAct || player->pPath->pRoom1->pRoom2->pLevel->dwLevelNo == 0)
		return;
	// We're looping over all items and setting 2 flags:
	// UNITFLAG_NO_EXPERIENCE - Whether the item has been checked for a drop notification (to prevent checking it again)
	// UNITFLAG_REVEALED      - Whether the item should be notified and drawn on the automap
	// To my knowledge these flags arent typically used on items. So we can abuse them for our own use.
	for (Room1* room1 = player->pAct->pRoom1; room1; room1 = room1->pRoomNext) {
		for (UnitAny* unit = room1->pUnitFirst; unit; unit = unit->pListNext) {
			if (unit->dwType == UNIT_ITEM && (unit->dwFlags & UNITFLAG_NO_EXPERIENCE) == 0x0) {
				DWORD dwFlags = unit->pItemData->dwFlags;
				LiveItem live(unit);
				UnitItemInfo &uInfo = live.Unit();
				if (live.Known()) {
					// Every rule that has a say about the map has a colour to say
					// it with, so there is nothing here to tell apart, and the
					// list already ends at the rule that asked to stop.
					for (const Action *action : GetItemMapActions(&uInfo)) {
						// Skip notification if ping level requirement not met
						if (action->pingLevel > Item::GetPingLevel()) continue;
						unit->dwFlags |= UNITFLAG_REVEALED;
						if ((*BH::MiscToggles2)["Item Detailed Notifications"].state
						  && ((*BH::MiscToggles2)["Item Close Notifications"].state || (dwFlags & ITEMFLAG_NEW))
						  && action->notifyColor != DEAD_COLOR) {
							std::string itemName = GetItemName(unit);
							size_t start_pos = 0;
							while ((start_pos = itemName.find('\n', start_pos)) != std::string::npos) {
								itemName.replace(start_pos, 1, " - ");
								start_pos += 3;
							}
							PrintText(ItemColorFromQuality(unit->pItemData->dwQuality), "%s", itemName.c_str());
							if (!action->noTracking && !IsTown(GetPlayerArea()) && action->pingLevel <= Item::GetTrackerPingLevel()) {
								ScreenInfo::AddDrop(unit);
							}
							if (!action->noTracking && !IsTown(GetPlayerArea())) {
								Session::NoteDrop({ unit->dwUnitId, itemName, uInfo.itemCode,
									unit->pItemData->dwQuality,
									(unsigned int)ItemColorFromQuality(unit->pItemData->dwQuality),
									action->pingLevel, GetPlayerArea() });
							}
							//PrintText(ItemColorFromQuality(unit->pItemData->dwQuality), "%s %x", itemName.c_str(), dwFlags);
							break;
						}
					}
				}
			}
			unit->dwFlags |= UNITFLAG_NO_EXPERIENCE;
		}
	}
}

// What the Forge last saved, which is all of the Forge the automap is drawn by.
void Maphack::TakeForgeMarks() {
	const unsigned int revision = BH::forge->GetStore().Revision();
	if (revision == drawnForgeRevision)
		return;
	drawnForgeRevision = revision;
	for (int rank = 0; rank < MonsterMarks::RankCount; rank++)
		drawnMonsterStyles[rank] = monsterStyles[rank];
	drawnMonsterRules = monsterRules.Get();
	drawnMonsterAuras = MonsterMarks::AurasAsked(drawnMonsterRules);
	for (int kind = 0; kind < ChestKind::KindCount; kind++)
		drawnChestStyles[kind] = chestStyles[kind];
	drawnSuperChestScope = superChestScope;
	drawnShrineMarks = shrineMarks.Get();
	automapDraw.forceUpdate();
}

void Maphack::OnAutomapDraw() {
	UnitAny* player = D2CLIENT_GetPlayerUnit();
	
	if (!player || !player->pAct || player->pPath->pRoom1->pRoom2->pLevel->dwLevelNo == 0)
		return;

	if (lastAct != player->pAct){
		lastAct = player->pAct;
		automapDraw.forceUpdate();
	}
	TakeForgeMarks();

	if (!IsInitialized()){
		Drawing::Texthook::Draw(10, 70, Drawing::None, 12, Gold, "Loading MPQ Data...");
	}
	
	automapDraw.draw([=](AsyncDrawBuffer &automapBuffer) -> void {
		POINT MyPos;
		Drawing::Hook::ScreenToAutomap(&MyPos,
			D2CLIENT_GetUnitX(D2CLIENT_GetPlayerUnit()),
			D2CLIENT_GetUnitY(D2CLIENT_GetPlayerUnit()));

		if (Toggles["Show Experience Range"].state) {
			int myX = D2CLIENT_GetUnitX(player);
			int myY = D2CLIENT_GetUnitY(player);
			unsigned int rangeColor = experienceRangeColor;
			unsigned int rangeOpacity = experienceRangeOpacity;
			automapBuffer.push([myX, myY, rangeColor, rangeOpacity]()->void {
				DrawExperienceRange(myX, myY, rangeColor, rangeOpacity);
			});
		}

		Level* level = player->pPath->pRoom1->pRoom2->pLevel;
		if (forgetOpenedAnchors.exchange(false))
			openedAnchors.clear();
		bool showChests = Toggles["Show Chests"].state;
		bool customShrines = Toggles[ShrineMarks::CustomizeSetting].state;
		std::vector<SuperChestAnchor> anchors;
		if (showChests)
			anchors = FindSuperChestAnchors(level);

		if (Toggles["Show Active Area Range"].state) {
			std::vector<RoomFrontier::Edge> frontier = TraceRoomFrontier(player->pPath->pRoom1);
			unsigned int frontierColor = roomFrontierColor;
			unsigned int frontierOpacity = roomFrontierOpacity;
			automapBuffer.push([frontier, frontierColor, frontierOpacity]()->void {
				DrawRoomFrontier(frontier, frontierColor, frontierOpacity);
			});
		}

		for (Room1* room1 = player->pAct->pRoom1; room1; room1 = room1->pRoomNext) {
			for (UnitAny* unit = room1->pUnitFirst; unit; unit = unit->pListNext) {
				//POINT automapLoc;
				DWORD xPos, yPos;

				// Draw monster on automap
				if (unit->dwType == UNIT_MONSTER && IsValidMonster(unit) && Toggles["Show Monsters"].state) {
					MonsterMarks::Facts facts;
					facts.txtId = unit->dwTxtFileNo;
					facts.boss = unit->pMonsterData->fBoss;
					facts.champion = unit->pMonsterData->fChamp;
					facts.minion = unit->pMonsterData->fMinion;
					facts.superUnique = unit->pMonsterData->fSuperUniq;
					facts.superUniqueId = unit->pMonsterData->wUniqueNo;
					facts.difficulty = D2CLIENT_GetDifficulty();
					for (unsigned int n = 0; n < MonsterMarks::EnchantSlots; n++)
						facts.enchants[n] = unit->pMonsterData->anEnchants[n];

					if (!Toggles["Show Normal Monsters"].state &&
							MonsterMarks::RankOf(facts) == MonsterMarks::Normal) {
						continue;
					}

					facts.level = D2COMMON_GetUnitStat(unit, STAT_LEVEL, 0);
					if (facts.HasEnchant(MonsterMarks::EnchantAura)) {
						for (unsigned int aura : drawnMonsterAuras)
							if (D2COMMON_GetUnitState(unit, aura) != 0)
								facts.auras.push_back(aura);
					}
					MapIconStyle style = MonsterMarks::Resolve(
						drawnMonsterStyles[MonsterMarks::RankOf(facts)], drawnMonsterRules, facts);
					if (!style.Draws())
						continue;

					//Determine immunities
					string szImmunities[] = { "\377c0p", "\377c8i", "\377c1i", "\377c9i", "\377c3i", "\377c2i" };
					string szResistances[] = { "\377c7r", "\377c8r", "\377c1r", "\377c9r", "\377c3r", "\377c2r" };
					DWORD dwImmunities[] = {
						STAT_DMGREDUCTIONPCT,
						STAT_MAGICDMGREDUCTIONPCT,
						STAT_FIRERESIST,
						STAT_LIGHTNINGRESIST,
						STAT_COLDRESIST,
						STAT_POISONRESIST
					};
					string immunityText;
					for (int n = 0; n < 6; n++) {
						int nImm = D2COMMON_GetUnitStat(unit, dwImmunities[n], 0);
						if (nImm >= 100) {
							immunityText += szImmunities[n];
						}
						else if (nImm >= monsterResistanceThreshold) {
							immunityText += szResistances[n];
						}
					}

					//Determine Enchantments
					string enchantText;
					string szEnchantments[] = {"\377c3m", "\377c1e", "\377c9e", "\377c3e"};
					string szCursed = "\377c;C";

					for (int n = 0; n < 9; n++) {
						if (Toggles["Monster Enchantments"].state && unit->pMonsterData->fBoss) {
							if (unit->pMonsterData->anEnchants[n] == ENCH_MANA_BURN)
								enchantText += szEnchantments[0];
							if (unit->pMonsterData->anEnchants[n] == ENCH_FIRE_ENCHANTED)
								enchantText += szEnchantments[1];
							if (unit->pMonsterData->anEnchants[n] == ENCH_LIGHTNING_ENCHANTED)
								enchantText += szEnchantments[2];
							if (unit->pMonsterData->anEnchants[n] == ENCH_COLD_ENCHANTED)
								enchantText += szEnchantments[3];
						}
						if (Toggles["Monster Curses"].state && unit->pMonsterData->fBoss) {
							if (unit->pMonsterData->anEnchants[n] == ENCH_CURSED)
								enchantText += szCursed;
						}
					}

					xPos = unit->pPath->xPos;
					yPos = unit->pPath->yPos;
					automapBuffer.push([immunityText, enchantText, style, xPos, yPos, MyPos]()->void{
						POINT automapLoc;
						Drawing::Hook::ScreenToAutomap(&automapLoc, xPos, yPos);
						if (immunityText.length() > 0)
							Drawing::Texthook::Draw(automapLoc.x, automapLoc.y - 8, Drawing::Center, 6, White, immunityText);
						if (enchantText.length() > 0)
							Drawing::Texthook::Draw(automapLoc.x, automapLoc.y - 14, Drawing::Center, 6, White, enchantText);
						UnitMarks::Draw(style, automapLoc.x, automapLoc.y, MyPos.x, MyPos.y);
					});
				}
				else if (unit->dwType == UNIT_MISSILE && Toggles["Show Missiles"].state) {
					if (IsSpentMissile(unit))
						continue;
					// Me, neutral, partied and hostile, counted from 1 in the
					// order MissileRelations names them.
					int relation = GetRelation(unit);
					if (relation == 0)
						continue;
					int color = 255;
					unsigned int opacity = Opacity::Full;
					if (relation >= 1 && relation <= (int)_countof(MissileRelations)) {
						color = missileColors[MissileRelations[relation - 1]];
						opacity = missileOpacities[MissileRelations[relation - 1]];
					}

					xPos = unit->pPath->xPos;
					yPos = unit->pPath->yPos;
					automapBuffer.push([color, opacity, unit, xPos, yPos]()->void{
						POINT automapLoc;
						Drawing::Hook::ScreenToAutomap(&automapLoc, xPos, yPos);
						Drawing::Boxhook::Draw(automapLoc.x - 1, automapLoc.y - 1, 2, 2, color,
							(Drawing::BoxTrans)Opacity::BoxMode(opacity, Drawing::BTHighlight));
					});
				}
				else if (unit->dwType == UNIT_ITEM && (unit->dwFlags & UNITFLAG_REVEALED) == UNITFLAG_REVEALED) {
					LiveItem live(unit);
					UnitItemInfo &uInfo = live.Unit();
					if (live.Known()) {
						// The list already ends at the rule that asked to stop.
						for (const Action *action : GetItemMapActions(&uInfo)) {
							// skip action if the ping level requirement isn't met
							if (action->pingLevel > Item::GetPingLevel()) continue;
							xPos = unit->pItemPath->dwPosX;
							yPos = unit->pItemPath->dwPosY;
							// A rule of the Forge's marks an item as a chest is
							// marked. The style is copied: the rule may be gone by
							// the time this is drawn.
							if (action->marker) {
								MapIconStyle style = *action->marker;
								automapBuffer.push_top_layer([style, xPos, yPos, MyPos]()->void{
									DrawMarker(style, xPos, yPos, MyPos);
								});
								continue;
							}
							auto color = action->colorOnMap;
							auto borderColor = action->borderColor;
							auto dotColor = action->dotColor;
							auto pxColor = action->pxColor;
							auto lineColor = action->lineColor;
							automapBuffer.push_top_layer(
									[color, unit, xPos, yPos, MyPos, borderColor, dotColor, pxColor, lineColor]()->void{
								POINT automapLoc;
								Drawing::Hook::ScreenToAutomap(&automapLoc, xPos, yPos);
								if (borderColor != UNDEFINED_COLOR)
									Drawing::Boxhook::Draw(automapLoc.x - 4, automapLoc.y - 4, 8, 8, borderColor, Drawing::BTHighlight);
								if (color != UNDEFINED_COLOR)
									Drawing::Boxhook::Draw(automapLoc.x - 3, automapLoc.y - 3, 6, 6, color, Drawing::BTHighlight);
								if (dotColor != UNDEFINED_COLOR)
									Drawing::Boxhook::Draw(automapLoc.x - 2, automapLoc.y - 2, 4, 4, dotColor, Drawing::BTHighlight);
								if (pxColor != UNDEFINED_COLOR)
									Drawing::Boxhook::Draw(automapLoc.x - 1, automapLoc.y - 1, 2, 2, pxColor, Drawing::BTHighlight);
								if (lineColor != UNDEFINED_COLOR) {
									Drawing::Linehook::Draw(MyPos.x, MyPos.y, automapLoc.x, automapLoc.y, lineColor);
								}
							});
						}
					}
					else {
						HandleUnknownItemCode(uInfo.itemCode, "on map");
					}
				}
				else if (unit->dwType == UNIT_OBJECT && unit->pObjectData &&
						unit->pObjectData->pTxt) {
					ObjectTxt* txt = unit->pObjectData->pTxt;
					ShrineKind::Kind shrine = ShrineKind::Classify(txt->nOperateFn,
						unit->pObjectData->Type);
					if (shrine != ShrineKind::NotMarked) {
						// Idle is a shrine that has not been used, or has
						// recharged since it was.
						const int marked = ShrineMarks::Find(drawnShrineMarks, shrine);
						if (!customShrines || marked < 0 || unit->dwMode != OBJ_MODE_IDLE)
							continue;
						MapIconStyle style = drawnShrineMarks[marked].style;
						if (!style.Draws())
							continue;
						int x = (int)unit->pObjectPath->dwPosX, y = (int)unit->pObjectPath->dwPosY;
						automapBuffer.push([style, x, y, MyPos]()->void {
							DrawMarker(style, x, y, MyPos);
						});
						continue;
					}
					if (!showChests)
						continue;
					ChestKind::ObjectFacts facts = { txt->nSelectable0 != 0, txt->nOperateFn,
						txt->nInitFn, unit->pObjectData->Type };
					if (!ChestKind::IsMarkable(facts))
						continue;
					ChestKind::Point at = { (int)unit->pObjectPath->dwPosX,
						(int)unit->pObjectPath->dwPosY };
					bool opened = unit->dwMode != 0;

					// A chest by an anchor is the chest the anchor stands for: the
					// anchor is drawn only while nothing in its place has been seen.
					bool atAnchor = false;
					if (facts.operateFn == ChestKind::OperateChest) {
						for (SuperChestAnchor& anchor : anchors) {
							if (!ChestKind::NearAny(at, { anchor.position }, CHEST_PRESET_REACH))
								continue;
							if (opened)
								anchor.sawOpened = true;
							else
								anchor.matched = true;
							atAnchor = true;
						}
					}
					if (opened)
						continue;

					ChestKind::Kind kind = ChestKind::Classify(facts, atAnchor,
						(ChestKind::SuperScope)drawnSuperChestScope);
					if (kind == ChestKind::NotMarked)
						continue;
					MapIconStyle style = drawnChestStyles[kind];
					if (!style.Draws())
						continue;
					int x = at.x, y = at.y;
					automapBuffer.push([style, x, y, MyPos]()->void {
						DrawMarker(style, x, y, MyPos);
					});
				}
			}
		}
		// The super chests no live chest has been seen in the place of: in rooms
		// not loaded yet, or that the chest has gone from.
		MapIconStyle superStyle = drawnChestStyles[ChestKind::SuperChest];
		for (const SuperChestAnchor& anchor : anchors) {
			if (anchor.matched)
				continue;
			std::tuple<DWORD, int, int> id(level->dwLevelNo, anchor.position.x,
				anchor.position.y);
			if (anchor.sawOpened)
				openedAnchors.insert(id);
			if (openedAnchors.count(id) || !superStyle.Draws())
				continue;
			int x = anchor.position.x, y = anchor.position.y;
			automapBuffer.push([superStyle, x, y, MyPos]()->void {
				DrawMarker(superStyle, x, y, MyPos);
			});
		}
		if (!Toggles["Display Level Names"].state)
			return;
		unsigned int layer = LayerOfLevel(level->dwLevelNo);
		for (const LevelList& exit : automapLevels) {
			if (exit.layer == layer) {
				string tombStar = (exit.levelId == player->pAct->pMisc->dwStaffTombLevel) ? "\377c2*" : "\377c4";
				POINT unitLoc;
				Hook::ScreenToAutomap(&unitLoc, exit.x, exit.y);
				char* name = UnicodeToAnsi(D2CLIENT_GetLevelName(exit.levelId));
				std::string nameStr = name;
				delete[] name;

				automapBuffer.push([nameStr, tombStar, unitLoc]()->void{
					Texthook::Draw(unitLoc.x, unitLoc.y - 15, Center, 6, Gold, "%s%s", nameStr.c_str(), tombStar.c_str());
				});
			}
		}
	});
}

// The patches follow the settings, so they are applied when a setting changes
// rather than being reapplied every frame in case one had.
void Maphack::OnSettingsChanged(const vector<string>& keys) {
	ResetPatches();
	// A map chosen, or the Game mode, in the middle of a game is revealed then.
	revealedAhead = false;
	// So a setting changed is seen on the map at once rather than when the
	// drawing is next worked out.
	automapDraw.forceUpdate();
}

void Maphack::OnGameJoin() {
	forgetOpenedAnchors = true;
	*p_D2CLIENT_AutomapOn = Toggles["Show Automap On Join"].state;
}

void Squelch(DWORD Id, BYTE button) {
	LPBYTE aPacket = new BYTE[7];	//create packet
	*(BYTE*)&aPacket[0] = 0x5d;	
	*(BYTE*)&aPacket[1] = button;	
	*(BYTE*)&aPacket[2] = 1;	
	*(DWORD*)&aPacket[3] = Id;
	D2NET_SendPacket(7, 0, aPacket);

	delete [] aPacket;	//clearing up data

	return;
}

void Maphack::OnGamePacketRecv(BYTE *packet, bool *block) {
	switch (packet[0]) {

	case 0x9c: {
		INT64 icode   = 0;
        char code[5]  = "";
        BYTE mode     = packet[1];
        DWORD gid     = *(DWORD*)&packet[4];
        BYTE dest     = ((packet[13] & 0x1C) >> 2);

        switch(dest)
        {
                case 0: 
                case 2:
                        icode = *(INT64 *)(packet+15)>>0x04;
                        break;
                case 3:
                case 4:
                case 6:
                        if(!((mode == 0 || mode == 2) && dest == 3))
                        {
                                if(mode != 0xF && mode != 1 && mode != 12)
                                        icode = *(INT64 *)(packet+17) >> 0x1C;
                                else
                                        icode = *(INT64 *)(packet+15) >> 0x04;
                        } 
                        else  
                                icode = *(INT64 *)(packet+17) >> 0x05;
                        break;
                default:
                        break;
        }

        memcpy(code, &icode, 4);
        if(code[3] == ' ') code[3] = '\0';

        //PrintText(1, "%s", code);

		//if(mode == 0x0 || mode == 0x2 || mode == 0x3) {
		//	BYTE ear = packet[10] & 0x01;
		//	if(ear) *block = true;
		//}
		break;
		}

	case 0xa8:
	case 0xa7: {
			//if(packet[1] == 0x0) {
			//	if(packet[6+(packet[0]-0xa7)] == 100) {
			//		UnitAny* pUnit = D2CLIENT_FindServerSideUnit(*(DWORD*)&packet[2], 0);
			//		if(pUnit)
			//			PrintText(1, "Alert: \377c4Player \377c2%s \377c4drank a \377c1Health \377c4potion!", pUnit->pPlayerData->szName);
			//	} else if (packet[6+(packet[0]-0xa7)] == 105) {
			//		UnitAny* pUnit = D2CLIENT_FindServerSideUnit(*(DWORD*)&packet[2], 0);
			//		if(pUnit)
			//			if(pUnit->dwTxtFileNo == 1)
			//				if(D2COMMON_GetUnitState(pUnit, 30))
			//					PrintText(1, "Alert: \377c4ES Sorc \377c2%s \377c4drank a \377c3Mana \377c4Potion!", pUnit->pPlayerData->szName);
			//	} else if (packet[6+(packet[0]-0xa7)] == 102) {//remove portal delay
			//		*block = true;
			//	}
			//}
			break;			   
		}
	case 0x94: {
			BYTE Count = packet[1];
			DWORD Id = *(DWORD*)&packet[2];
			for(DWORD i = 0;i < Count;i++) {
				BaseSkill S{};
				S.Skill = *(WORD*)&packet[6+(3*i)];
				S.Level = *(BYTE*)&packet[8+(3*i)];
				Skills[Id].push_back(S);
			}
			//for(vector<BaseSkill>::iterator it = Skills[Id].begin();  it != Skills[Id].end(); it++)
			//	PrintText(1, "Skill %d, Level %d", it->Skill, it->Level);
			break;
		}
	case 0x5b: {	//36   Player In Game      5b [WORD Packet Length] [DWORD Player Id] [BYTE Char Type] [NULLSTRING[16] Char Name] [WORD Char Lvl] [WORD Party Id] 00 00 00 00 00 00 00 00
			WORD lvl = *(WORD*)&packet[24];
			DWORD Id = *(DWORD*)&packet[3];
			char* name = (char*)&packet[8];
			UnitAny* Me = D2CLIENT_GetPlayerUnit();
			if(!Me)
				return;
			else if (!strcmp(name, Me->pPlayerData->szName))
				return;
			//if(lvl < 9)
			//	Squelch(Id, 3);
		}			//2 = mute, 3 = squelch, 4 = hostile
	}
}

// What is revealed ahead of the player being there: the maps chosen, and in the
// Game mode the town layer of every act. Puts the automap back on the layer of
// the level the player is in.
void Maphack::RevealAhead(Level* current) {
	const int acts = (*p_D2CLIENT_ExpCharFlag) ? 5 : 4;
	const std::vector<RevealPlan::Stop> stops = RevealPlan::Ahead(Settings::Set::Read(revealAhead),
		maps, revealType == MaphackRevealGame, acts, current->dwLevelNo, LayerOfLevel);

	for (size_t at = 0; at < stops.size();) {
		const int act = stops[at].act;
		std::vector<unsigned int> layers;
		for (; at < stops.size() && stops[at].act == act; at++)
			layers.push_back(stops[at].layer);
		RevealLayers(act, layers);
	}
	if (!stops.empty())
		InitLayer(current->dwLevelNo);
}

// Reveals the levels of an act that are on the given automap layers, leaving
// the automap on the last of them it had anything to reveal on.
void Maphack::RevealLayers(int act, const std::vector<unsigned int>& layers) {
	UnitAny* player = D2CLIENT_GetPlayerUnit();
	if (!player || !player->pAct)
		return;

	std::vector<int> levels;
	for (unsigned int layer : layers) {
		const std::vector<int> onLayer = revealed.Plan(act, layer, LayerOfLevel);
		levels.insert(levels.end(), onLayer.begin(), onLayer.end());
	}
	if (levels.empty()) {
		for (unsigned int layer : layers)
			revealed.MarkLayerRevealed(layer);
		return;
	}

	// A copy of the act made from the game's seed, so that levels the game has
	// not made yet can be read without touching its own. It is given no automap
	// callbacks: with them D2Common's town setup (0xCD10) has the client reveal
	// each room of a town as the town is made, switching the automap to the
	// town's layer and back for every room.
	Act* pAct = D2COMMON_LoadAct(act - 1, player->pAct->dwMapSeed, *p_D2CLIENT_ExpCharFlag, 0,
		D2CLIENT_GetDifficulty(), NULL, RevealPlan::FirstLevel(act), NULL, NULL);
	if (!pAct)
		return;

	if (pAct->pMisc) {
		for (int levelNo : levels) {
			Level* pLevel = GetLevel(pAct, levelNo);
			if (!pLevel)
				continue;
			if (!pLevel->pRoom2First)
				D2COMMON_InitLevel(pLevel);
			RevealLevel(pLevel);
		}
	}

	D2COMMON_UnloadAct(pAct);
	for (unsigned int layer : layers)
		revealed.MarkLayerRevealed(layer);
}

// Reveals a level, making its layer the automap's own.
void Maphack::RevealLevel(Level* level) {
	if (!level || level->dwLevelNo >= RevealPlan::LevelLimit)
		return;

	if (revealed.LevelRevealed(level->dwLevelNo))
		return;

	InitLayer(level->dwLevelNo);

	// Iterate every room in the level.
	for(Room2* room = level->pRoom2First; room; room = room->pRoom2Next) {
		bool roomData = false;

		//Add Room1 Data if it is not already there.
		if (!room->pRoom1) {
			D2COMMON_AddRoomData(level->pMisc->pAct, level->dwLevelNo, room->dwPosX, room->dwPosY, room->pRoom1);
			roomData = true;
		}

		//Make sure we have Room1
		if (!room->pRoom1)
			continue;

		//Reveal the room
		D2CLIENT_RevealAutomapRoom(room->pRoom1, TRUE, *p_D2CLIENT_AutomapLayer);

		//Reveal the presets
		RevealRoom(room);

		//Remove Data if Added
		if (roomData)
			D2COMMON_RemoveRoomData(level->pMisc->pAct, level->dwLevelNo, room->dwPosX, room->dwPosY, room->pRoom1);
	}

	revealed.MarkLevelRevealed(level->dwLevelNo);
}

void Maphack::RevealRoom(Room2* room) {
	//Grabs all the preset units in room.
	for (PresetUnit* preset = room->pPreset; preset; preset = preset->pPresetNext)
	{
		int cellNo = -1;
		
		// Special NPC Check
		if (preset->dwType == UNIT_MONSTER)
		{
			// Izual Check
			if (preset->dwTxtFileNo == 256)
				cellNo = 300;
			// Hephasto Check
			if (preset->dwTxtFileNo == 745)
				cellNo = 745;
		// Special Object Check
		} else if (preset->dwType == UNIT_OBJECT) {
			// Countess Chest Check
			if (preset->dwTxtFileNo == 371) 
				cellNo = 301;
			// Act 2 Orifice Check
			else if (preset->dwTxtFileNo == 152) 
				cellNo = 300;
			// Frozen Anya Check
			else if (preset->dwTxtFileNo == 460) 
				cellNo = 1468; 
			// Canyon / Arcane Waypoint Check
			else if ((preset->dwTxtFileNo == 402) && (room->pLevel->dwLevelNo == 46))
				cellNo = 0;
			// Hell Forge Check
			else if (preset->dwTxtFileNo == 376)
				cellNo = 376;

			// If it isn't special, check for a preset.
			if (cellNo == -1 && preset->dwTxtFileNo < OBJECT_TXT_ROWS) {
				ObjectTxt *obj = D2COMMON_GetObjectTxt(preset->dwTxtFileNo);
				if (obj)
					cellNo = obj->nAutoMap;//Set the cell number then.
			}
		} else if (preset->dwType == UNIT_TILE) {
			for (RoomTile* tile = room->pRoomTiles; tile; tile = tile->pNext) {
				if (*(tile->nNum) == preset->dwTxtFileNo) {
					LevelList exit;
					exit.levelId = tile->pRoom2->pLevel->dwLevelNo;
					exit.x = (preset->dwPosX + (room->dwPosX * 5));
					exit.y = (preset->dwPosY + (room->dwPosY * 5));
					exit.layer = LayerOfLevel(room->pLevel->dwLevelNo);
					automapLevels.push_back(exit);
					break;
				}
			}
		}

		//Draw the cell if wanted.
		if ((cellNo > 0) && (cellNo < 1258))
		{
			AutomapCell* cell = D2CLIENT_NewAutomapCell();

			cell->nCellNo = cellNo;
			int x = (preset->dwPosX + (room->dwPosX * 5));
			int y = (preset->dwPosY + (room->dwPosY * 5));
			cell->xPixel = (((x - y) * 16) / 10) + 1;
			cell->yPixel = (((y + x) * 8) / 10) - 3;

			D2CLIENT_AddAutomapCell(cell, &((*p_D2CLIENT_AutomapLayer)->pObjects));
		}

	}
	return;
}

AutomapLayer* Maphack::InitLayer(int level) {
	//Get the layer for the level.
	AutomapLayer2 *layer = D2COMMON_GetLayer(level);

	//Insure we have found the Layer.
	if (!layer)
		return NULL;

	//Initalize the layer!
	return (AutomapLayer*)D2CLIENT_InitAutomapLayer(layer->nLayerNo);
}

Level* Maphack::GetLevel(Act* pAct, int level)
{
	//Insure that the shit we are getting is good.
	if (level < 0 || !pAct)
		return NULL;

	//Loop all the levels in this act
	
	for(Level* pLevel = pAct->pMisc->pLevelFirst; pLevel; pLevel = pLevel->pNextLevel)
	{
		//Check if we have reached a bad level.
		if (!pLevel)
			break;

		//If we have found the level, return it!
		if (pLevel->dwLevelNo == level && pLevel->dwPosX > 0)
			return pLevel;
	}
	//Default old-way of finding level.
	return D2COMMON_GetLevel(pAct->pMisc, level);
}

int HoverMonsterColor(UnitAny *pUnit) {
	int color = White;
	if (pUnit->pMonsterData->fBoss)
		color = Gold;
	if (pUnit->pMonsterData->fChamp)
		color = Blue;
	return color;
}
int HoverObjectPatch(UnitAny* pUnit, DWORD tY, DWORD unk1, DWORD unk2, DWORD tX, wchar_t *wTxt)
{
	if (!pUnit || pUnit->dwType != UNIT_MONSTER || pUnit->pMonsterData->pMonStatsTxt->bAlign != MONSTAT_ALIGN_ENEMY)
		return 0;
	DWORD dwImmunities[] = {
		STAT_DMGREDUCTIONPCT,
		STAT_MAGICDMGREDUCTIONPCT,
		STAT_FIRERESIST,
		STAT_LIGHTNINGRESIST,
		STAT_COLDRESIST,
		STAT_POISONRESIST
	};
	int dwResistances[] = {
		0,0,0,0,0,0
	};
	for (int n = 0; n < 6; n++) {
		dwResistances[n] = D2COMMON_GetUnitStat(pUnit, dwImmunities[n], 0);
	}
	double maxhp = (double)(D2COMMON_GetUnitStat(pUnit, STAT_MAXHP, 0) >> 8);
	double hp = (double)(D2COMMON_GetUnitStat(pUnit, STAT_HP, 0) >> 8);
	POINT p = Texthook::GetTextSize(wTxt, 1);
	int center = tX + (p.x / 2);
	int y = tY - p.y;
	Texthook::Draw(center, y - 12, Center, 6, White, L"\377c7%d \377c8%d \377c1%d \377c9%d \377c3%d \377c2%d", dwResistances[0], dwResistances[1], dwResistances[2], dwResistances[3], dwResistances[4], dwResistances[5]);
	Texthook::Draw(center, y, Center, 6, White, L"\377c%d%s", HoverMonsterColor(pUnit), wTxt);
	Texthook::Draw(center, y + 8, Center, 6, White, L"%.0f%%", (hp / maxhp) * 100.0);
	return 1;
}


void __declspec(naked) Weather_Interception()
{
	__asm {
		je rainold
		xor al,al
rainold:
		ret 0x04
	}
}

BOOL __fastcall InfravisionPatch(UnitAny *unit)
{
	return false;
}

void __declspec(naked) Lighting_Interception()
{
	__asm {
		je lightold
		mov eax,0xff
		mov byte ptr [esp+4+0], al
		mov byte ptr [esp+4+1], al
		mov byte ptr [esp+4+2], al
		add dword ptr [esp], 0x72;
		ret
		lightold:
		push esi
		call D2COMMON_GetLevelIdFromRoom_I;
		ret
	}
}

void __declspec(naked) Infravision_Interception()
{
	__asm {
		mov ecx, esi
		call InfravisionPatch
		add dword ptr [esp], 0x72
		ret
	}
}

VOID __stdcall Shake_Interception(LPDWORD lpX, LPDWORD lpY)
{

	*p_D2CLIENT_xShake = 0;
	*p_D2CLIENT_yShake = 0;

}

//basically call HoverObjectPatch, if that function returns 0 execute
//the normal display code used basically for any hovered 
//object text (stash, merc, akara, etc...). if it returned 1
//that means we did our custom display text and shouldn't
//execute the draw method
void __declspec(naked) HoverObject_Interception()
{
	static DWORD rtn = 0;
	__asm {
		pop rtn
		push eax
		push ecx
		push edx
		call D2CLIENT_HoveredUnit_I
		push[esp + 0x10]
		push eax
		call HoverObjectPatch
		cmp eax, 0
		je origobjectname
		push rtn
		ret 0x28
		origobjectname:
		add esp, 0x8
		pop edx
		pop ecx
		pop eax
		call D2WIN_DrawTextBuffer
		push rtn
		ret
	}
}

//credits to https://github.com/jieaido/d2hackmap/blob/master/SkipNpcMessage.cpp
void  __declspec(naked) NPCMessageLoopPatch_ASM()
{
	__asm {
		test eax, eax
		jne noje
		mov eax, [mSkipQuestMessage]
		cmp eax, 0
		je oldje
		cmp[fSkipMessageReq], 0
		je oldje
		add[mSkipMessageTimer], 1
		cmp[mSkipMessageTimer], eax
		jle oldje
		mov[mSkipMessageTimer], 0
		mov eax, 1
		ret
	oldje :
		xor eax, eax
		add dword ptr[esp], 0xB9  // 0F84B8000000
	noje :
		ret
	}
}

void __declspec(naked) NPCQuestMessageStartPatch_ASM()
{
	__asm {
		mov[fSkipMessageReq], 1
		mov[mSkipMessageTimer], 0
		//oldcode:
		mov ecx, dword ptr[esi + 0x0C]
		movzx edx, di
		ret
	}
}

void __declspec(naked) NPCQuestMessageEndPatch1_ASM()
{
	__asm {
		mov[fSkipMessageReq], 0
		//oldcode:
		mov eax, dword ptr[esp + 0x24]
		mov ecx, dword ptr[esp + 0x20]
		ret
	}
}

void __declspec(naked) NPCQuestMessageEndPatch2_ASM()
{
	__asm {
		mov[fSkipMessageReq], 0
		//oldcode:
		mov edx, 1
		ret
	}
}

#pragma optimize( "", on)
