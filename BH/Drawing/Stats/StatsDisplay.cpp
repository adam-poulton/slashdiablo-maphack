#include "StatsDisplay.h"
#include "../Atoms/Texthook/Texthook.h"
#include "../Atoms/Framehook/Framehook.h"
#include "../Atoms/Boxhook/Boxhook.h"
#include "../../D2Ptrs.h"
#include "../../BH.h"
#include "../../Modules/Settings/SettingsRegistry.h"
#include "../../Modules/Tracking/HudStyle.h"
#include "../Opacity/Opacity.h"

using namespace Drawing;

namespace {

// A single frame breakpoint: reaching "required" faster cast/hit recovery yields "frames"
// frames. Tables are ordered from the highest requirement down to the base (0) entry.
struct Breakpoint {
	int frames;
	int required;
};

struct BreakpointTable {
	const Breakpoint *entries;
	size_t count;
};

template <size_t N>
BreakpointTable Table(const Breakpoint (&entries)[N]) {
	BreakpointTable table = { entries, N };
	return table;
}

// Faster Cast Rate
const Breakpoint FCR_AMAZON[] = { {11,152}, {12,99}, {13,68}, {14,48}, {15,32}, {16,22}, {17,14}, {18,7}, {19,0} };
const Breakpoint FCR_SORCERESS_LIGHTNING[] = { {11,194}, {12,117}, {13,78}, {14,52}, {15,35}, {16,23}, {17,15}, {18,7}, {19,0} };
const Breakpoint FCR_SORCERESS[] = { {7,200}, {8,105}, {9,63}, {10,37}, {11,20}, {12,9}, {13,0} };
const Breakpoint FCR_NECROMANCER_VAMPIRE[] = { {13,180}, {14,120}, {15,86}, {16,65}, {17,48}, {18,35}, {19,24}, {20,18}, {21,11}, {22,6}, {23,0} };
const Breakpoint FCR_NECROMANCER[] = { {9,125}, {10,75}, {11,48}, {12,30}, {13,18}, {14,9}, {15,0} };
const Breakpoint FCR_PALADIN[] = { {9,125}, {10,75}, {11,48}, {12,30}, {13,18}, {14,9}, {15,0} };
const Breakpoint FCR_BARBARIAN[] = { {7,200}, {8,105}, {9,63}, {10,37}, {11,20}, {12,9}, {13,0} };
const Breakpoint FCR_DRUID_WOLF[] = { {9,157}, {10,95}, {11,60}, {12,40}, {13,26}, {14,14}, {15,6}, {16,0} };
const Breakpoint FCR_DRUID_BEAR[] = { {9,163}, {10,99}, {11,63}, {12,40}, {13,26}, {14,15}, {15,7}, {16,0} };
const Breakpoint FCR_DRUID[] = { {10,163}, {11,99}, {12,68}, {13,46}, {14,30}, {15,19}, {16,10}, {17,4}, {18,0} };
const Breakpoint FCR_ASSASSIN[] = { {9,174}, {10,102}, {11,65}, {12,42}, {13,27}, {14,16}, {15,8}, {16,0} };

// Faster Hit Recovery
const Breakpoint FHR_AMAZON[] = { {3,600}, {4,174}, {5,86}, {6,52}, {7,32}, {8,20}, {9,13}, {10,6}, {11,0} };
const Breakpoint FHR_SORCERESS[] = { {4,1480}, {5,280}, {6,142}, {7,86}, {8,60}, {9,42}, {10,30}, {11,20}, {12,14}, {13,9}, {14,5}, {15,0} };
const Breakpoint FHR_NECROMANCER[] = { {4,377}, {5,152}, {6,86}, {7,56}, {8,39}, {9,26}, {10,16}, {11,10}, {12,5}, {13,0} };
const Breakpoint FHR_PALADIN[] = { {2,4680}, {3,200}, {4,86}, {5,48}, {6,27}, {7,15}, {8,7}, {9,0} };
const Breakpoint FHR_BARBARIAN[] = { {2,4680}, {3,200}, {4,86}, {5,48}, {6,27}, {7,15}, {8,7}, {9,0} };
const Breakpoint FHR_DRUID_WOLF[] = { {2,280}, {3,86}, {4,42}, {5,20}, {6,9}, {7,0} };
const Breakpoint FHR_DRUID_BEAR[] = { {4,360}, {5,152}, {6,86}, {7,54}, {8,37}, {9,24}, {10,16}, {11,10}, {12,5}, {13,0} };
const Breakpoint FHR_DRUID[] = { {4,456}, {5,174}, {6,99}, {7,63}, {8,42}, {9,29}, {10,19}, {11,13}, {12,7}, {13,3}, {14,0} };
const Breakpoint FHR_ASSASSIN[] = { {2,4680}, {3,200}, {4,86}, {5,48}, {6,27}, {7,15}, {8,7}, {9,0} };

// Lightning (0x31) and Chain Lightning (0x35) use a slower casting animation on the sorceress.
bool HasLightningSkillSelected(UnitAny *unit) {
	if (!unit || !unit->pInfo)
		return false;
	Skill *selected[] = { unit->pInfo->pLeftSkill, unit->pInfo->pRightSkill };
	for (int i = 0; i < (int)_countof(selected); i++) {
		if (!selected[i] || !selected[i]->pSkillInfo)
			continue;
		WORD skillId = selected[i]->pSkillInfo->wSkillId;
		if (skillId == 0x31 || skillId == 0x35)
			return true;
	}
	return false;
}

void GetBreakpointTables(UnitAny *unit, int charClass, BreakpointTable &fcr, BreakpointTable &fhr) {
	switch (charClass) {
		case CLASS_AMA:
			fcr = Table(FCR_AMAZON);
			fhr = Table(FHR_AMAZON);
			break;
		case CLASS_SOR:
			fcr = HasLightningSkillSelected(unit) ?
				Table(FCR_SORCERESS_LIGHTNING) : Table(FCR_SORCERESS);
			fhr = Table(FHR_SORCERESS);
			break;
		case CLASS_NEC:
			fcr = D2COMMON_GetUnitState(unit, STATE_MONSTERSET) ?
				Table(FCR_NECROMANCER_VAMPIRE) : Table(FCR_NECROMANCER);
			fhr = Table(FHR_NECROMANCER);
			break;
		case CLASS_PAL:
			fcr = Table(FCR_PALADIN);
			fhr = Table(FHR_PALADIN);
			break;
		case CLASS_BAR:
			fcr = Table(FCR_BARBARIAN);
			fhr = Table(FHR_BARBARIAN);
			break;
		case CLASS_DRU:
			if (D2COMMON_GetUnitState(unit, STATE_WOLF)) {
				fcr = Table(FCR_DRUID_WOLF);
				fhr = Table(FHR_DRUID_WOLF);
			} else if (D2COMMON_GetUnitState(unit, STATE_BEAR)) {
				fcr = Table(FCR_DRUID_BEAR);
				fhr = Table(FHR_DRUID_BEAR);
			} else {
				fcr = Table(FCR_DRUID);
				fhr = Table(FHR_DRUID);
			}
			break;
		case CLASS_ASN:
		default:
			fcr = Table(FCR_ASSASSIN);
			fhr = Table(FHR_ASSASSIN);
			break;
	}
}

// How much more is needed for the next breakpoint, as a suffix to append to the stat.
std::string NextBreakpointSuffix(const BreakpointTable &table, int value) {
	for (size_t i = 0; i < table.count; i++) {
		if (value >= table.entries[i].required) {
			if (i == 0)
				return " \377c5(max)";
			return " \377c5(+" + std::to_string(table.entries[i - 1].required - value) + ")";
		}
	}
	return "";
}

}  // namespace

StatsDisplay *StatsDisplay::display;

StatsDisplay::StatsDisplay(std::string name) {
	int yPos = 10;
	int width = 240;

	InitializeCriticalSection(&crit);
	SetY(yPos);
	SetXSize(width);

	LoadConfig();
	LoadSettings();

	SetName(name);
	SetActive(true);
	SetMinimized(true);

	// Owned by the display and not by a module, so no module is told when one of
	// them changes. Nothing has to be: each is read out of its variable as it is
	// used.
	Settings::AddKey(GetName(), Settings::Section::ScreenCharacterStats, "Character Stats",
		"Character stats", &statsKey,
		"Opens a panel with your breakpoints, resistances and damage.");
	Settings::AddSlider(GetName(), Settings::Section::ScreenCharacterStats, "Character Stats Background Opacity",
		"Background opacity", &background, 0, HudStyle::BackgroundMax,
		HudStyle::BackgroundStep, "%",
		"How solid the stats panel's background is. 0% removes it.");

	display = this;
}

// What the settings window changes, read once and again on a reload. Apart from
// LoadConfig, which runs every time the panel is opened: a key bound in the
// window and not yet saved would be put back to what the file says by the very
// press that used it.
void StatsDisplay::LoadSettings() {
	BH::config->ReadKey("Character Stats", "VK_8", statsKey);
	BH::config->ReadInt("Character Stats Background Opacity", background, Opacity::Full);
	background = HudStyle::SnapBackground(background);
}

StatsDisplay::~StatsDisplay() {
	Lock();
	// Remove all hooks associated with the display
	while (Hooks.size() > 0) {
		delete (*Hooks.begin());
	}
	Unlock();
	DeleteCriticalSection(&crit);
}

void StatsDisplay::LoadConfig(){
	int height = 342 + 8 * 3 + 16 * 6;
	customStats.clear();

	BH::config->ReadToggle("Stats on Right", "None", false, Toggles["Stats on Right"]);

	vector<pair<string, string>> stats;
	BH::config->ReadMapList("Stat Screen", stats);
	for (unsigned int i = 0; i < stats.size(); i++) {
		std::transform(stats[i].first.begin(), stats[i].first.end(), stats[i].first.begin(), ::tolower);
		if (StatMap.count(stats[i].first) > 0) {
			StatProperties *sp = StatMap[stats[i].first];
			DisplayedStat *customStat = new DisplayedStat();
			customStat->name = stats[i].first;
			customStat->useValue = false;
			std::transform(customStat->name.begin(), customStat->name.end(), customStat->name.begin(), ::tolower);
			// Getting rid of the check for sp->saveParamBits > 0 to display weapon mastery values
			// if a param is supplied it will be used
			int num = -1;
			stringstream ss(Trim(stats[i].second));
			if (!(ss >> num).fail() && num > 0) {
				customStat->useValue = true;
				customStat->value = num;
			}
			customStats.push_back(customStat);
		}
	}
	if (customStats.size() > 0) {
		height += (customStats.size() * 16) + 8;
	}

	int xPos = Toggles["Stats on Right"].state ?
		*p_D2CLIENT_ScreenSizeX - 10 - GetXSize() : 10;
	SetX(xPos);
	SetYSize(height);
}

void StatsDisplay::SetX(unsigned int newX) {
	if (newX >= 0 && newX <= Hook::GetScreenWidth()) {
		Lock();
		x = newX;
		Unlock();
	}
}

void StatsDisplay::SetY(unsigned int newY) {
	if (newY >= 0 && newY <= Hook::GetScreenHeight()) {
		Lock();
		y = newY;
		Unlock();
	}
}

void StatsDisplay::SetXSize(unsigned int newXSize) {
	if (newXSize >= 0 && newXSize <= (Hook::GetScreenWidth() - GetX())) {
		Lock();
		xSize = newXSize;
		Unlock();
	}
}

void StatsDisplay::SetYSize(unsigned int newYSize) {
	if (newYSize >= 0 && newYSize <= (Hook::GetScreenHeight() - GetY())) {
		Lock();
		ySize = newYSize;
		Unlock();
	}
}

bool StatsDisplay::InRange(unsigned int x, unsigned int y) {
	return IsActive() &&
		x >= GetX() && y >= GetY() &&
		x <= GetX() + GetXSize() && y <= GetY() + GetYSize();
}

bool StatsDisplay::At(unsigned int x, unsigned int y) {
	return !display->IsMinimized() && display->InRange(x, y);
}

void StatsDisplay::Draw() {
	display->Lock();
	display->OnDraw();
	display->Unlock();
}

void StatsDisplay::OnDraw() {
	UnitAny *unit = D2CLIENT_GetPlayerUnit();
	bool isMerc = false;
	if (!unit)
		return;
	int column1 = GetX() + 5;
	int column2 = column1 + GetXSize() / 2;

	if (!IsMinimized()) {
		if (D2CLIENT_GetUIState(UI_MERC)) {
			unit = D2CLIENT_GetMercUnit();
			isMerc = true;
		}
		for(std::list<Hook*>::iterator it = Hooks.begin(); it != Hooks.end(); it++)
			(*it)->OnDraw();

		int y = GetY();
		RECT pRect;
		pRect.left = GetX();
		pRect.top = y;
		pRect.right = x + GetXSize();
		pRect.bottom = y + GetYSize();

		if (background > 0) {
			Drawing::Boxhook::Draw(GetX(),GetY(), GetXSize(), GetYSize(), Tokens::Fill::Base,
				(BoxTrans)Opacity::BoxMode(background, BTBlack));
			Drawing::Framehook::DrawEdge(GetX(), GetY(), GetXSize(), GetYSize());
		}

		Texthook::Draw(column1, (y += 8), None, 6, Gold,
				"Name:\377c0 %s",
				isMerc ? "\377c;Mercenary" : unit->pPlayerData->szName);
		Texthook::Draw(pRect.right - 5, y, Right, 6, Gold,
				L"Level:\377c0 %d",
				(int)D2COMMON_GetUnitStat(unit, STAT_LEVEL, 0));
		Texthook::Draw(pRect.right - 5, y + 12, Right, 6, Gold,
				L"Additional XP:\377c: %d%%",
				(int)D2COMMON_GetUnitStat(unit, STAT_ADDEXPERIENCE, 0));

		y += 8;

		BnetData* pData = (*p_D2LAUNCH_BnData);
		int xPacMultiplier = pData->nCharFlags & PLAYER_TYPE_EXPANSION ? 2 : 1;
		int resPenalty[3] = { RES_PENALTY_CLS_NORM, RES_PENALTY_CLS_NM, RES_PENALTY_CLS_HELL };
		int penalty = resPenalty[D2CLIENT_GetDifficulty()] * xPacMultiplier;
		int fMax = (int)D2COMMON_GetUnitStat(unit, STAT_MAXFIRERESIST, 0) + 75;
		int cMax = (int)D2COMMON_GetUnitStat(unit, STAT_MAXCOLDRESIST, 0) + 75;
		int lMax = (int)D2COMMON_GetUnitStat(unit, STAT_MAXLIGHTNINGRESIST, 0) + 75;
		int pMax = (int)D2COMMON_GetUnitStat(unit, STAT_MAXPOISONRESIST, 0) + 75;
		int pLengthReduce = (int)D2COMMON_GetUnitStat(unit, STAT_POISONLENGTHREDUCTION, 0);

		Texthook::Draw(column1, (y += 16), None, 6, Red, L"\377c4Fire Resist:\377c1 %d \377c0/ %d", (int)D2COMMON_GetUnitStat(unit, STAT_FIRERESIST, 0) + penalty, fMax);
		Texthook::Draw(column1, (y += 16), None, 6, Blue, L"\377c4Cold Resist:\377c3 %d \377c0/ %d", (int)D2COMMON_GetUnitStat(unit, STAT_COLDRESIST, 0) + penalty, cMax);
		Texthook::Draw(column1, (y += 16), None, 6, Yellow, L"\377c4Lightning Resist:\377c9 %d \377c0/ %d", (int)D2COMMON_GetUnitStat(unit, STAT_LIGHTNINGRESIST, 0) + penalty, lMax);
		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				L"Poison Resist:\377c2 %d \377c0/ %d  \377c4Length:\377c: %d%%",
				(int)D2COMMON_GetUnitStat(unit, STAT_POISONRESIST, 0) + penalty,
				pMax,
				(100 - penalty - pLengthReduce)
				);
		y += 8;

		int fAbsorb = (int)D2COMMON_GetUnitStat(unit, STAT_FIREABSORB, 0);
		int fAbsorbPct = (int)D2COMMON_GetUnitStat(unit, STAT_FIREABSORBPERCENT, 0);
		int cAbsorb = (int)D2COMMON_GetUnitStat(unit, STAT_COLDABSORB, 0);
		int cAbsorbPct = (int)D2COMMON_GetUnitStat(unit, STAT_COLDABSORBPERCENT, 0);
		int lAbsorb = (int)D2COMMON_GetUnitStat(unit, STAT_LIGHTNINGABSORB, 0);
		int lAbsorbPct = (int)D2COMMON_GetUnitStat(unit, STAT_LIGHTNINGABSORBPERCENT, 0);
		int mAbsorb = (int)D2COMMON_GetUnitStat(unit, STAT_MAGICABSORB, 0);
		int mAbsorbPct = (int)D2COMMON_GetUnitStat(unit, STAT_MAGICABSORBPERCENT, 0);
		Texthook::Draw(column1, (y += 16), None, 6, Red, L"\377c4Absorption: \377c1%d\377c0/\377c1%d%c \377c3%d\377c0/\377c3%d%c \377c9%d\377c0/\377c9%d%c \377c8%d\377c0/\377c8%d%c", fAbsorb, fAbsorbPct, '%', cAbsorb, cAbsorbPct, '%', lAbsorb, lAbsorbPct, '%', mAbsorb, mAbsorbPct, '%');

		int dmgReduction = (int)D2COMMON_GetUnitStat(unit, STAT_DMGREDUCTION, 0);
		int dmgReductionPct = (int)D2COMMON_GetUnitStat(unit, STAT_DMGREDUCTIONPCT, 0);
		int magReduction = (int)D2COMMON_GetUnitStat(unit, STAT_MAGICDMGREDUCTION, 0);
		int magReductionPct = (int)D2COMMON_GetUnitStat(unit, STAT_MAGICDMGREDUCTIONPCT, 0);
		Texthook::Draw(column1, (y += 16), None, 6, Tan, L"\377c4Damage Reduction: \377c7%d\377c0/\377c7%d%c \377c8%d\377c0/\377c8%d%c", dmgReduction, dmgReductionPct, '%', magReduction, magReductionPct, '%');
		y += 8;

		int fMastery = (int)D2COMMON_GetUnitStat(unit, STAT_FIREMASTERY, 0);
		int cMastery = (int)D2COMMON_GetUnitStat(unit, STAT_COLDMASTERY, 0);
		int lMastery = (int)D2COMMON_GetUnitStat(unit, STAT_LIGHTNINGMASTERY, 0);
		int pMastery = (int)D2COMMON_GetUnitStat(unit, STAT_POISONMASTERY, 0);
		int mMastery = (int)D2COMMON_GetUnitStat(unit, STAT_PASSIVEMAGICDMGMASTERY, 0);

		int fPierce = (int)D2COMMON_GetUnitStat(unit, STAT_PSENEMYFIRERESREDUC, 0);
		int cPierce = (int)D2COMMON_GetUnitStat(unit, STAT_PSENEMYCOLDRESREDUC, 0);
		int lPierce = (int)D2COMMON_GetUnitStat(unit, STAT_PSENEMYLIGHTNRESREDUC, 0);
		int pPierce = (int)D2COMMON_GetUnitStat(unit, STAT_PSENEMYPSNRESREDUC, 0);
		int mPierce = (int)D2COMMON_GetUnitStat(unit, STAT_PASSIVEMAGICRESREDUC, 0);
		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				L"Elemental Mastery:\377c1 %d%%\377c3 %d%%\377c9 %d%%\377c2 %d%%\377c8 %d%%",
				fMastery, cMastery, lMastery, pMastery, mMastery);
		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				L"Elemental Pierce:\377c1 %d%%\377c3 %d%%\377c9 %d%%\377c2 %d%%\377c8 %d%%",
				fPierce, cPierce, lPierce, pPierce, mPierce);
		int classNum = pData->nCharClass;
		auto classArMod = CharList[classNum]->toHitFactor - 35;
		int dexAR = (int)D2COMMON_GetUnitStat(unit, STAT_DEXTERITY, 0) * 5 + classArMod;
		int gearAR = (int)D2COMMON_GetUnitStat(unit, STAT_ATTACKRATING, 0);

		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				L"Base AR:\377c5 dex:\377c0 %d\377c5 equip:\377c0% d\377c5 total:\377c0 %d",
				dexAR, gearAR, dexAR + gearAR);

		int gearDef = (int)D2COMMON_GetUnitStat(unit, STAT_DEFENSE, 0);
		int dexDef = (int)D2COMMON_GetUnitStat(unit, STAT_DEXTERITY, 0) / 4;
		
		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				L"Base Def:\377c5 dex:\377c0 %d\377c5 equip:\377c0 %d\377c5 total:\377c0 %d",
				dexDef, gearDef, dexDef + gearDef);

		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				L"Base Damage:\377c5 1h:\377c0 %d-%d\377c5 2h:\377c0 %d-%d",
				(int)D2COMMON_GetUnitStat(unit, STAT_MINIMUMDAMAGE, 0),
				(int)D2COMMON_GetUnitStat(unit, STAT_MAXIMUMDAMAGE, 0),
				(int)D2COMMON_GetUnitStat(unit, STAT_SECONDARYMINIMUMDAMAGE, 0),
				(int)D2COMMON_GetUnitStat(unit, STAT_SECONDARYMAXIMUMDAMAGE, 0));

		y += 8;

		int castRate = (int)D2COMMON_GetUnitStat(unit, STAT_FASTERCAST, 0);
		int hitRecovery = (int)D2COMMON_GetUnitStat(unit, STAT_FASTERHITRECOVERY, 0);

		// Breakpoints are per character class, so they don't apply to the mercenary
		std::string nextCastRate, nextHitRecovery;
		if (!isMerc) {
			BreakpointTable fcrTable, fhrTable;
			GetBreakpointTables(unit, pData->nCharClass, fcrTable, fhrTable);
			nextCastRate = NextBreakpointSuffix(fcrTable, castRate);
			nextHitRecovery = NextBreakpointSuffix(fhrTable, hitRecovery);
		}

		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				"Cast Rate:\377c0 %d%s",
				castRate, nextCastRate.c_str()
				);
		Texthook::Draw(column2, y, None, 6, Gold,
				L"Block Rate:\377c0 %d",
				(int)D2COMMON_GetUnitStat(unit, STAT_FASTERBLOCK, 0)
				);
		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				"Hit Recovery:\377c0 %d%s",
				hitRecovery, nextHitRecovery.c_str()
				);
		Texthook::Draw(column2, y, None, 6, Gold,
				L"Run/Walk:\377c0 %d",
				(int)D2COMMON_GetUnitStat(unit, STAT_FASTERRUNWALK, 0)
				);
		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				L"Attack Rate:\377c0 %d",
				(int)D2COMMON_GetUnitStat(unit, STAT_ATTACKRATE, 0));
		Texthook::Draw(column2, y, None, 6, Gold,
				L"IAS:\377c0 %d",
				(int)D2COMMON_GetUnitStat(unit, STAT_IAS, 0));

		y += 8;

		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				L"Crushing Blow:\377c0 %d",
				(int)D2COMMON_GetUnitStat(unit, STAT_CRUSHINGBLOW, 0));
		Texthook::Draw(column2, y, None, 6, Gold,
				L"Open Wounds: \377c0%d",
				(int)D2COMMON_GetUnitStat(unit, STAT_OPENWOUNDS, 0));
		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				L"Deadly Strike:\377c0 %d",
				(int)D2COMMON_GetUnitStat(unit, STAT_DEADLYSTRIKE, 0));
		Texthook::Draw(column2, y, None, 6, Gold,
				L"Critical Strike: \377c0%d",
				(int)D2COMMON_GetUnitStat(unit, STAT_CRITICALSTRIKE, 0));
		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				L"Life Leech:\377c1 %d",
				(int)D2COMMON_GetUnitStat(unit, STAT_LIFELEECH, 0));
		Texthook::Draw(column2, y, None, 6, Gold,
				L"Mana Leech:\377c3 %d",
				(int)D2COMMON_GetUnitStat(unit, STAT_MANALEECH, 0));
		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				L"Projectile Pierce:\377c0 %d",
				(int)D2COMMON_GetUnitStat(unit, STAT_PIERCINGATTACK, 0) +
				(int)D2COMMON_GetUnitStat(unit, STAT_PIERCE, 0)
				);

		y += 8;

		int minFire = (int)D2COMMON_GetUnitStat(unit, STAT_MINIMUMFIREDAMAGE, 0);
		int maxFire = (int)D2COMMON_GetUnitStat(unit, STAT_MAXIMUMFIREDAMAGE, 0);
		int minLight = (int)D2COMMON_GetUnitStat(unit, STAT_MINIMUMLIGHTNINGDAMAGE, 0);
		int maxLight = (int)D2COMMON_GetUnitStat(unit, STAT_MAXIMUMLIGHTNINGDAMAGE, 0);
		int minCold = (int)D2COMMON_GetUnitStat(unit, STAT_MINIMUMCOLDDAMAGE, 0);
		int maxCold = (int)D2COMMON_GetUnitStat(unit, STAT_MAXIMUMCOLDDAMAGE, 0);
		int minPoison = (int)D2COMMON_GetUnitStat(unit, STAT_MINIMUMPOISONDAMAGE, 0);
		int maxPoison = (int)D2COMMON_GetUnitStat(unit, STAT_MAXIMUMPOISONDAMAGE, 0);
		int poisonLength = (int)D2COMMON_GetUnitStat(unit, STAT_POISONDAMAGELENGTH, 0);
		int poisonLengthOverride = (int)D2COMMON_GetUnitStat(unit, STAT_SKILLPOISONOVERRIDELEN, 0);
		if (poisonLengthOverride > 0) {
			poisonLength = poisonLengthOverride;
		}
		int minMagic = (int)D2COMMON_GetUnitStat(unit, STAT_MINIMUMMAGICALDAMAGE, 0);
		int maxMagic = (int)D2COMMON_GetUnitStat(unit, STAT_MAXIMUMMAGICALDAMAGE, 0);
		int addedPhys = (int)D2COMMON_GetUnitStat(unit, STAT_ADDSDAMAGE, 0);
		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				L"Added Damage:\377c0 %d",
				addedPhys);
		Texthook::Draw(column2, y, None, 6, Orange,
				"%d-%d",
				minMagic, maxMagic);
		Texthook::Draw(column1, (y += 16), None, 6, Red,
				"%d-%d",
				minFire, maxFire);
		Texthook::Draw(column2, y, None, 6, Blue,
				"%d-%d",
				minCold, maxCold);
		Texthook::Draw(column1, (y += 16), None, 6, Yellow,
				"%d-%d",
				minLight, maxLight);
		Texthook::Draw(column2, y, None, 6, Green,
				"%d-%d over %.1fs",
				(int)(minPoison / 256.0 * poisonLength),
				(int)(maxPoison / 256.0 * poisonLength),
				poisonLength / 25.0);

		y += 8;

		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				L"Magic Find:\377c3 %d",
				(int)D2COMMON_GetUnitStat(unit, STAT_MAGICFIND, 0)
				);
		Texthook::Draw(column2, y, None, 6, Gold,
				L"Gold Find:\377c9 %d",
				(int)D2COMMON_GetUnitStat(unit, STAT_GOLDFIND, 0));

		Texthook::Draw(column1, (y += 16), None, 6, Gold,
				L"Stash Gold:\377c9 %d",
				(int)D2COMMON_GetUnitStat(unit, STAT_GOLDBANK, 0));

		void* quests = D2CLIENT_GetQuestInfo();
		
		Texthook::Draw(column2, y, None, 6, Gold,
				L"Cow King:\377c0 %s", D2COMMON_GetQuestFlag(quests, THE_SEARCH_FOR_CAIN, QFLAG_CUSTOM_6) ? L"killed" : L"alive");

		bool hasAndyQuest = D2COMMON_GetQuestFlag(quests, SISTERS_TO_THE_SLAUGHTER, QFLAG_UPDATE_QUEST_LOG)
			| D2COMMON_GetQuestFlag(quests, SISTERS_TO_THE_SLAUGHTER, QFLAG_QUEST_COMPLETED_BEFORE);
		bool hasDuryQuest = D2COMMON_GetQuestFlag(quests, THE_SEVEN_TOMBS, QFLAG_UPDATE_QUEST_LOG)
			| D2COMMON_GetQuestFlag(quests, THE_SEVEN_TOMBS, QFLAG_QUEST_COMPLETED_BEFORE);

		Texthook::Draw(column1, (y += 16), None, 6, Gold,
			L"Andy Bugged:\377c0 %s", !hasAndyQuest ? L"n/a" : (D2COMMON_GetQuestFlag(quests, SISTERS_TO_THE_SLAUGHTER, QFLAG_QUEST_COMPLETED_BEFORE) ? L"no" : L"yes"));

		Texthook::Draw(column2, y, None, 6, Gold,
			L"Dury Bugged:\377c0 %s", !hasDuryQuest ? L"n/a" : (D2COMMON_GetQuestFlag(quests, THE_SEVEN_TOMBS, QFLAG_CUSTOM_1) ? L"no" : L"yes"));

		if (customStats.size() > 0) {
			y += 8;
			for (unsigned int i = 0; i < customStats.size(); i++) {
				int secondary = customStats[i]->useValue ? customStats[i]->value : 0;
				int stat = (int)D2COMMON_GetUnitStat(unit, STAT_NUMBER(customStats[i]->name), secondary);
				if (secondary > 0) {
					Texthook::Draw(column1, (y += 16), None, 6, Gold, "%s[%d]:\377c0 %d",
							customStats[i]->name.c_str(), secondary, stat);
				} else {
					Texthook::Draw(column1, (y += 16), None, 6, Gold, "%s:\377c0 %d",
							customStats[i]->name.c_str(), stat);
				}
			}
		}
	}
}

bool StatsDisplay::KeyClick(bool bUp, BYTE bKey, LPARAM lParam) {
	display->Lock();
	bool block = display->OnKey(bUp, bKey, lParam);
	display->Unlock();
	return block;
}

bool StatsDisplay::OnKey(bool up, BYTE kkey, LPARAM lParam) {
	UnitAny *unit = D2CLIENT_GetPlayerUnit();
	if (!unit)
		return false;

	if (IsMinimized()) {
		if (!up && kkey == statsKey) {
			LoadConfig();
			SetMinimized(false);
			return true;
		}
	} else {
		if (!up && (kkey == statsKey || kkey == VK_ESCAPE)) {
			SetMinimized(true);
			return true;
		}
	}
	return false;
}

bool StatsDisplay::Click(bool up, unsigned int mouseX, unsigned int mouseY) {
	display->Lock();
	bool block = display->OnClick(up, mouseX, mouseY);
	display->Unlock();
	return block;
}

bool StatsDisplay::OnClick(bool up, unsigned int x, unsigned int y) {
	UnitAny *unit = D2CLIENT_GetPlayerUnit();
	if (!unit)
		return false;

	if (!IsMinimized() && InRange(x, y)) {
		SetMinimized(true);
		return true;
	}
	return false;
}
