#include "Screeninfo.h"
#include "../../About.h"
#include "../../BH.h"
#include "../../D2Ptrs.h"
#include "../../D2Stubs.h"
#include "../Item/ItemDisplay.h"
#include "../../MPQReader.h"
#include "../../D2Version.h"
#include "../../D2gl.h"
#include "../../D2Helpers.h"
#include "../Settings/SettingsRegistry.h"
#include "../Tracking/HudStyleSettings.h"
#include "../Tracking/PlacedHud.h"
#include <time.h>
#include <cmath>
#include <iomanip>
#include <numeric>
#include <filesystem>

using namespace Drawing;

map<std::string, Toggle> ScreenInfo::Toggles;

// How many decimal places the experience meter writes its percentages to. One
// place is already finer than a single kill moves the number by; three is where
// the digits stop meaning anything at the width the meter is drawn to.
#define MIN_EXP_PRECISION		1
#define MAX_EXP_PRECISION		3
#define STEP_EXP_PRECISION		1
#define DEFAULT_EXP_PRECISION	3

static unsigned int expPrecision = DEFAULT_EXP_PRECISION;

namespace {
	// The experience meter and the automap's lines are text on the game with
	// nothing behind it until that is asked for.
	const HudStyle::Options kMeterStyle = { "Experience Meter", HudStyle::Lines,
		{ HudStyle::SizeSmall, Tokens::Text::Body, Tokens::Text::Body, 0,
			HudStyle::StandardBackground, HudStyle::StandardBorder, false }, false };
	const HudStyle::Options kAutomapStyle = { "Automap Info", HudStyle::Lines,
		{ HudStyle::SizeMedium, Gold, Gold, 0, HudStyle::StandardBackground,
			HudStyle::StandardBorder, false }, true };

	HudStyle::Style meterStyle = kMeterStyle.defaults;
	HudStyle::Style automapStyle = kAutomapStyle.defaults;
	bool automapMinimapFont = true;
	bool automapCustomized = false;

	// Where the automap's lines are drawn while they are not customized: their right
	// edge, in from the screen's, the top of the first, and from one to the next.
	const int kPlainLinesRight = 10;
	const int kPlainLinesTop = 6;
	const int kPlainLineHeight = 16;

	// Where the meter is drawn: its middle, from the middle of the screen, and the
	// line its text stands on, up from the foot of it. Larger text grows upwards,
	// away from the control panel.
	const int kMeterLeftOfMiddle = 100;
	const int kMeterBaseline = 53;

	// The bit of D2CLIENT_PanelsOpen for a panel over the right half of the screen.
	const DWORD kRightPanelOpen = 1;

	bool buffTimersOn = true;

	// The game steps through Skills.txt in records of this size, and reads how
	// long a skill's state lasts and which state it is from these places in one.
	static_assert(sizeof(SkillsTxt) == 0x23C, "a record of Skills.txt");
	static_assert(offsetof(SkillsTxt, dwAuraLenCalc) == 0x60, "auralencalc");
	static_assert(offsetof(SkillsTxt, wAuraState) == 0x80, "aurastate");
	static_assert(offsetof(SkillsTxt, wAuraTargetState) == 0x82, "auratargetstate");

	// Whether a player in this mode is part way through using a skill.
	bool IsUsingSkill(DWORD mode) {
		switch (mode) {
		case PLAYER_MODE_ATTACK1:
		case PLAYER_MODE_ATTACK2:
		case PLAYER_MODE_CAST:
		case PLAYER_MODE_THROW:
		case PLAYER_MODE_KICK:
		case PLAYER_MODE_USESKILL1:
		case PLAYER_MODE_USESKILL2:
		case PLAYER_MODE_USESKILL3:
		case PLAYER_MODE_USESKILL4:
		case PLAYER_MODE_SEQUENCE:
			return true;
		}
		return false;
	}

	// Whether a player in this mode is alive.
	bool IsAlive(DWORD mode) {
		return mode != PLAYER_MODE_DEATH && mode != PLAYER_MODE_DEAD;
	}

	// Whether using the skill gives the state, to its user or to those it is used on.
	bool Gives(int skill, BYTE state) {
		const sgptDataTable* tables = *p_D2COMMON_sgptDataTable;
		if (skill < 0 || (DWORD)skill >= tables->dwSkillsRecs)
			return false;
		const SkillsTxt& record = tables->pSkillsTxt[skill];
		return record.wAuraState == state || record.wAuraTargetState == state;
	}

	// How many frames the skill's state lasts at a level, as its formula comes to
	// for the player. None for a skill whose state lasts as long as something else
	// does, as an aura's or a summoned spirit's.
	int FramesOf(UnitAny* player, int skill, int level) {
		const SkillsTxt& record = (*p_D2COMMON_sgptDataTable)->pSkillsTxt[skill];
		return D2COMMON_EvalSkillCalc(player, record.dwAuraLenCalc, skill, level);
	}

	// The skill and the level a state on the player came from, which the server
	// sends among the state's stats. False for a state sent without them.
	bool OriginOf(UnitAny* player, BYTE state, BuffTimer::Origin* origin) {
		const StatList* list = D2COMMON_GetStatList(player, state, 0);
		if (!list)
			return false;
		bool skill = false, level = false;
		for (WORD i = 0; i < list->wStatCount1; i++) {
			const Stat& stat = list->pStat[i];
			if (stat.wStatIndex == STAT_MODIFIERLISTSKILL) {
				origin->skill = (int)stat.dwStatValue;
				skill = true;
			} else if (stat.wStatIndex == STAT_MODIFIERLISTLEVEL) {
				origin->level = (int)stat.dwStatValue;
				level = true;
			}
		}
		return skill && level;
	}

	const int kSkillShout = 138;
	const int kSkillBattleOrders = 149;
	const int kSkillBattleCommand = 155;

	// Whether the skill is one of the war cries that reach the party, and which.
	bool WarCryOf(int skill, BuffTimer::WarCry* cry) {
		switch (skill) {
		case kSkillShout: *cry = BuffTimer::Shout; return true;
		case kSkillBattleOrders: *cry = BuffTimer::BattleOrders; return true;
		case kSkillBattleCommand: *cry = BuffTimer::BattleCommand; return true;
		}
		return false;
	}

	// The points the player has put in a skill, which is none for one that only
	// an item lends.
	int PointsIn(UnitAny* player, int skill) {
		for (Skill* known = player->pInfo ? player->pInfo->pFirstSkill : NULL; known;
				known = known->pNextSkill) {
			if (known->pSkillInfo && known->pSkillInfo->wSkillId == skill &&
					known->dwOwnerId == (DWORD)-1)
				return (int)known->dwSkillLevel;
		}
		return 0;
	}

	// The points of everybody who may have given the player a war cry: the
	// player, should a cast of their own have gone unseen, with the points they
	// have, and each barbarian of their party who is near enough for the game to
	// have them, with those one of that level is taken to have in a game of this
	// difficulty.
	std::vector<BuffTimer::WarCryPoints> WarCryGivers(UnitAny* player,
			const BuffTimer::WarCryPoints& own) {
		std::vector<BuffTimer::WarCryPoints> givers(1, own);
		const RosterUnit* self = NULL;
		for (const RosterUnit* one = *p_D2CLIENT_PlayerUnitList; one && !self; one = one->pNext) {
			if (one->dwUnitId == player->dwUnitId)
				self = one;
		}
		if (!self || self->wPartyId == INVALID_PARTY_ID)
			return givers;
		for (const RosterUnit* one = *p_D2CLIENT_PlayerUnitList; one; one = one->pNext) {
			if (one != self && one->dwClassId == CLASS_BAR && one->wPartyId == self->wPartyId &&
					D2CLIENT_FindServerSideUnit(one->dwUnitId, UNIT_PLAYER))
				givers.push_back(BuffTimer::AssumedWarCries(one->wLevel, D2CLIENT_GetDifficulty()));
		}
		return givers;
	}

	// How many frames a state somebody else's skill gave the player lasts. A war
	// cry lasts par8 frames longer for each point its giver has in the other
	// two, where the formula counts the player's own.
	int FramesFromOther(UnitAny* player, const BuffTimer::Origin& origin) {
		int frames = FramesOf(player, origin.skill, origin.level);
		BuffTimer::WarCry cry;
		if (WarCryOf(origin.skill, &cry)) {
			const BuffTimer::WarCryPoints own(PointsIn(player, kSkillShout),
				PointsIn(player, kSkillBattleOrders), PointsIn(player, kSkillBattleCommand));
			const int theirs = BuffTimer::GiverSynergy(cry, origin.level, WarCryGivers(player, own));
			const SkillsTxt& record = (*p_D2COMMON_sgptDataTable)->pSkillsTxt[origin.skill];
			frames += (theirs - own.InOthers(cry)) * (int)record.dwParam8;
		}
		return frames;
	}

	// The icons from this one on are of debuffs.
	const unsigned int kFirstDebuff = 39;

	// Where a buff's time left is written: a band across the foot of its icon,
	// dark enough to read text on whatever the icon is.
	const int kTimerBandHeight = 9;

	// The colon drawn between a timer's minutes and seconds in the game's own
	// caption font: a clear pixel after the minutes, then its dots. The seconds
	// follow at once, since a digit carries a clear pixel on its left.
	const int kTimerDotGap = 1;
	const int kTimerDotWidth = 2;
	const int kTimerColonWidth = kTimerDotGap + kTimerDotWidth;
	// The palette's match for muted text.
	const int kTimerMutedDot = Tokens::Fill::Mark;
}

// ExpByLevel is indexed by level - 1, so level 99 is the last level the table
// can describe a span for.
#define MAX_CHAR_LEVEL 99

// Progress through the given level, as a percentage. A character's stats read
// back as zero for the first few frames after a game is joined, so both the
// level and the resulting percentage are clamped: an experience total that does
// not belong to the level would otherwise underflow the unsigned subtraction and
// report percentages in the thousands.
static double LevelProgressPct(DWORD experience, int level) {
	if (level < 1)
		level = 1;
	if (level > MAX_CHAR_LEVEL)
		level = MAX_CHAR_LEVEL;

	const double base = (double)ExpByLevel[level - 1];
	const double span = (double)ExpByLevel[level] - base;
	if (span <= 0.0)
		return 0.0;

	const double pct = ((double)experience - base) / span * 100.0;
	if (pct < 0.0)
		return 0.0;
	if (pct > 100.0)
		return 100.0;
	return pct;
}

void ScreenInfo::OnLoad() {
	LoadConfig();
	

	//buffs
	buffs = { STATE_QUICKNESS,STATE_FADE,STATE_CLOAKED,STATE_VENOMCLAWS,STATE_SHOUT,STATE_BATTLEORDERS,STATE_BATTLECOMMAND,STATE_OAKSAGE,STATE_CYCLONEARMOR,STATE_HURRICANE,STATE_BONEARMOR,STATE_HOLYSHIELD,STATE_FROZENARMOR,STATE_SHIVERARMOR,STATE_CHILLINGARMOR,STATE_ENCHANT,STATE_ENERGYSHIELD,STATE_THUNDERSTORM, STATE_SHRINE_EXPERIENCE,
	//auras
	STATE_MIGHT, STATE_PRAYER, STATE_RESISTFIRE, STATE_HOLYFIRE, STATE_THORNS, STATE_DEFIANCE, STATE_RESISTCOLD, STATE_BLESSEDAIM, STATE_STAMINA, STATE_RESISTLIGHT, STATE_CONCENTRATION, STATE_HOLYWIND, STATE_CLEANSING, STATE_HOLYSHOCK, STATE_SANCTUARY, STATE_MEDITATION, STATE_FANATICISM, STATE_REDEMPTION, STATE_CONVICTION, STATE_RESISTALL,
	//debuffs
	STATE_AMPLIFYDAMAGE, STATE_WEAKEN, STATE_DECREPIFY, STATE_LOWERRESIST, STATE_POISON, STATE_COLD };

	buffNames = { L"Burst of Speed", L"Fade", L"Cloak of Shadows", L"Venom", L"Shout", L"Battle Orders", L"Battle Command", L"Oak Sage", L"Cyclone Armor", L"Hurricane", L"Bone Armor", L"Holy Shield", L"Frozen Armor", L"Shiver Armor", L"Chilling Armor", L"Enchant", L"Energy Shield", L"Thunder Storm", L"Experience Shrine",
	L"Might", L"Prayer", L"Resist Fire", L"Holy Fire", L"Thorns", L"Defiance", L"Resist Cold", L"Blessed Aim", L"Vigor", L"Resist Lightning", L"Concentration", L"Holy Freeze", L"Cleansing", L"Holy Shock", L"Sanctuary", L"Meditation", L"Fanaticism", L"Redemption", L"Conviction", L"Salvation", 
	L"Amplify Damage", L"Weaken", L"Decrepify", L"Lower Resist", L"Poisoned", L"Frozen"	};
	
	Settings::AddToggle(GetName(), Settings::Section::ScreenExperience, "Experience Meter",
		"Experience meter", &Toggles["Experience Meter"],
		"Shows your progress to the next level, how much this game has added, and experience per second.");
	Settings::AddSlider(GetName(), Settings::Section::ScreenExperience, "Experience Meter Precision",
		"Decimal places", &expPrecision,
		MIN_EXP_PRECISION, MAX_EXP_PRECISION, STEP_EXP_PRECISION, "",
		"How precise the percentages are. More decimals help at high levels, where each kill "
		"adds very little.",
		"Experience Meter");
	HudStyle::Register(kMeterStyle, GetName(), Settings::Section::ScreenExperience, "Experience Meter",
		meterStyle);

	Settings::AddBool(GetName(), Settings::Section::ScreenOverlays, "Buff Timers",
		"Buff timers", &buffTimersOn,
		"Counts down the time left on your buffs and curses. Curses are gray because they can "
		"end early. Times for another Barbarian's war cries are estimates.");

	Settings::AddBool(GetName(), Settings::Section::AutomapText, "Automap Info Customize",
		"Customize automap text", &automapCustomized,
		"Lets you change the size, color and background of the info text on the automap. Off "
		"keeps it plain gold.");
	HudStyle::Register(kAutomapStyle, GetName(), Settings::Section::AutomapText,
		"Automap Info Customize", automapStyle);
	Settings::AddBool(GetName(), Settings::Section::AutomapText, "Automap Info Minimap Font",
		"Match the D2GL minimap font", &automapMinimapFont,
		"Uses the same lettering as the clock on D2GL's minimap. Only applies if you play "
		"with D2GL and its HD text.", "Automap Info Customize");

	bhText = new Texthook(OutOfGame, 795, 6, "%s", About::Lines()[0].c_str());
	bhText->SetAlignment(Right);
	bhText->SetColor(Gold);

	d2VersionText = new Texthook(OutOfGame, 795, 18, D2Version::GetHumanReadableVersion());
	d2VersionText->SetAlignment(Right);
	d2VersionText->SetColor(White);
	d2VersionText->SetFont(1);

	if (BH::cGuardLoaded) {
		Texthook* cGuardText = new Texthook(Perm, 790, 23, "\377c4cGuard Loaded");
		cGuardText->SetAlignment(Right);
	}
	gameTimer = GetTickCount();
	nTotalGames = 0;
	szGamesToLevel = "";
	szTimeToLevel = "";
	szLastXpGainPer = "";
	szLastXpPerSec = "";
	szLastGameTime = "";
	szLastTotalKillsPerSec = "";
	szLastUniqueKillsPerSec = "";
	szLastChampKillsPerSec = "";
	szLastTotalKillsPerMin = "";
	szLastUniqueKillsPerMin = "";
	szLastChampKillsPerMin = "";
	automap["GAMESTOLVL"] = szGamesToLevel;
	automap["TIMETOLVL"] = szTimeToLevel;
	automap["LASTXPPERCENTGAINED"] = szLastXpGainPer;
	automap["LASTXPPERSEC"] = szLastXpPerSec;
	automap["LASTGAMETIME"] = szLastGameTime;
	automap["LASTTOTALKILLSPERSEC"] = szLastTotalKillsPerSec;
	automap["LASTUNIQUEKILLSPERSEC"] = szLastUniqueKillsPerSec;
	automap["LASTCHAMPKILLSPERSEC"] = szLastChampKillsPerSec;
	automap["LASTTOTALKILLSPERMIN"] = szLastTotalKillsPerMin;
	automap["LASTUNIQUEKILLSPERMIN"] = szLastUniqueKillsPerMin;
	automap["LASTCHAMPKILLSPERMIN"] = szLastChampKillsPerMin;
	automap["SESSIONGAMECOUNT"] = to_string(nTotalGames);
	killscounter["total"] = 0;
	killscounter["unique"] = 0;
	killscounter["champ"] = 0;
}

void ScreenInfo::LoadConfig() {
	BH::config->ReadToggle("Experience Meter", "VK_NUMPAD7", true, Toggles["Experience Meter"]);

	// Held to the range on load: the value is written into a format string every
	// frame the meter is up, whether or not the settings window is ever opened.
	BH::config->ReadInt("Experience Meter Precision", expPrecision, DEFAULT_EXP_PRECISION);
	if (expPrecision < MIN_EXP_PRECISION)
		expPrecision = MIN_EXP_PRECISION;
	if (expPrecision > MAX_EXP_PRECISION)
		expPrecision = MAX_EXP_PRECISION;

	HudStyle::Read(kMeterStyle, meterStyle);

	buffTimersOn = true;
	BH::config->ReadBoolean("Buff Timers", buffTimersOn);

	BH::config->ReadArray("AutomapInfo", automapInfo);
	automapCustomized = false;
	BH::config->ReadBoolean("Automap Info Customize", automapCustomized);
	HudStyle::Read(kAutomapStyle, automapStyle);
	automapMinimapFont = true;
	BH::config->ReadBoolean("Automap Info Minimap Font", automapMinimapFont);
	
	BH::config->ReadToggle("Run Details On Join", "None", false, Toggles["Run Details On Join"]);
	BH::config->ReadToggle("Save Run Details", "None", false, Toggles["Save Run Details"]);
	BH::config->ReadString("Save Run Details Location", szSavePath);

	runDetailsColumns.clear();
	BH::config->ReadMapList("Run Details", runDetailsColumns);

	const string delimiter = ",";
	szColumnHeader = accumulate(runDetailsColumns.begin(), runDetailsColumns.end(), string(),
		[delimiter](const string& s, const pair<const string, const string>& p) {
		return s + (s.empty() ? string() : delimiter) + p.first;
	});
	szColumnData = accumulate(runDetailsColumns.begin(), runDetailsColumns.end(), string(),
		[delimiter](const string& s, const pair<const string, const string>& p) {
		return s + (s.empty() ? string() : delimiter) + p.second;
	});

	BH::config->ReadAssoc("Skill Warning", SkillWarnings);
	SkillWarningMap.clear();
	for (auto it = SkillWarnings.cbegin(); it != SkillWarnings.cend(); it++) {
		if (StringToBool((*it).second)) {
			// If the key is a number, it means warn when that state expires
			DWORD stateId = 0;
			stringstream ss((*it).first);
			if (!(ss >> stateId).fail()) {
				SkillWarningMap[stateId] = GetStateCode(stateId).name;
			}
		}
	}
}

void ScreenInfo::OnGameJoin() {
	joined = true;
}

void ScreenInfo::OnLoop() {
	if (D2CLIENT_GetPlayerUnit() && joined.exchange(false))
		StartGame();
}

void ScreenInfo::StartGame() {
	automap["LAST_TOTALKILLED"] = to_string(killscounter["total"]);
	automap["LAST_UNIQUEKILLED"] = to_string(killscounter["unique"]);
	automap["LAST_CHAMPKILLED"] = to_string(killscounter["champ"]);
	UnitsOverall.clear();
	UnitsDead.clear();
	killscounter["total"] = 0;
	killscounter["unique"] = 0;
	killscounter["champ"] = 0;
	BnetData* pInfo = (*p_D2LAUNCH_BnData);
	UnitAny* unit = D2CLIENT_GetPlayerUnit();
	if (unit) {
		std::string title = (std::string)"Diablo II - ";
		if (strlen(pInfo->szAccountName) > 0) {
			title += (std::string)pInfo->szAccountName + " - ";
		}
		title += unit->pPlayerData->szName;
		// On the loop, whose thread the window belongs to: from any other this
		// waits for the window to answer, which it does not while a game loads.
		if (!SetWindowText(D2GFX_GetHwnd(), title.c_str())) {
			printf("Failed setting window text, error: %d\n\n", GetLastError());
		}
	}	
	manageConv = false;
	manageBuffs = true;
	//}
	activeBuffs = {};
	statesBegun.clear();
	lastCast = BuffTimer::Cast();
	buffTimers.ForgetStates();

	if (bFailedToWrite) {
		bFailedToWrite = false;
		string path = ReplaceAutomapTokens(szSavePath);
		for (int i = 0; i < 5; i++) {
			PrintText(Red, "FILE \"%s\" IS LOCKED BY ANOTHER PROCESS! LAST RUN DATA WAS NOT SAVED!", ReplaceAutomapTokens(szSavePath));
		}
	}

	gameTimer = GetTickCount();
	UnitAny* pUnit = D2CLIENT_GetPlayerUnit();
	startExperience = (DWORD)D2COMMON_GetUnitStat(pUnit, STAT_EXP, 0);
	if (currentPlayer.compare(0, 16, pUnit->pPlayerData->szName) != 0) {
		szGamesToLevel = "";
		szTimeToLevel = "";
		szLastXpGainPer = "";
		szLastXpPerSec = "";
		szLastGameTime = "";
	}
	fill_n(aPlayerCountAverage, 8, 0);

	BnetData* pData = (*p_D2LAUNCH_BnData);

	char* szDiff[3] = { "Normal", "Nightmare", "Hell" };
	currentPlayer = string(pUnit->pPlayerData->szName);
	startLevel = (int)D2COMMON_GetUnitStat(pUnit, STAT_LEVEL, 0);
	// The player's stats are not always populated this early. Drop a partial
	// snapshot so OnDraw captures the level and the experience together: a start
	// experience that does not belong to the start level makes every figure the
	// meter derives from it wrong for the rest of the game.
	if (startLevel == 0)
		startExperience = 0;
	RecordStartSnapshot();

	time_t t
		= chrono::system_clock::to_time_t(chrono::system_clock::now());

	string path = ReplaceAutomapTokens(szSavePath);

	automap["JOINDATE"] = FormatTime(t, "%F");
	automap["JOINTIME"] = FormatTime(t, "%T%z");
	automap["GAMENAME"] = pData->szGameName;
	string runname = SimpleGameName(pData->szGameName);
	automap["RUNNAME"] = runname;
	if (runcounter.find(runname) == runcounter.end()) {
		runcounter[runname] = 0;
	}
	automap["GAMEPASS"] = pData->szGamePass;
	automap["GAMEDESC"] = pData->szGameDesc;
	automap["GAMEIP"] = pData->szGameIP;
	automap["GAMEDIFF"] = szDiff[D2CLIENT_GetDifficulty()];
	automap["ACCOUNTNAME"] = pData->szAccountName;
	automap["CHARNAME"] = pUnit->pPlayerData->szName;
	automap["SESSIONGAMECOUNT"] = to_string(++nTotalGames);
	automap["TOTALKILLED"] = to_string(killscounter["total"]);
	automap["UNIQUEKILLED"] = to_string(killscounter["unique"]);
	automap["CHAMPKILLED"] = to_string(killscounter["champ"]);
	/*
	string p = ReplaceAutomapTokens(szSavePath);
	cRunData = new Config(p + ".dat");
	if (!cRunData->Parse()) {
		cRunData->SetConfigName(p + ".dat");
		std::ofstream os;
		os.open(cRunData->GetConfigName(), std::ios_base::out);
		os << endl;
		os.close();
	}
	cRunData->ReadAssoc(pUnit->pPlayerData->szName, runs);
	if (runs.find(runname) == runs.end()) {
		runs[runname] = 0;
		std::ofstream os;
		os.open(cRunData->GetConfigName(), std::ios_base::app);
		os << pUnit->pPlayerData->szName << "[" << runname << "]: 0" << endl;
		os.close();
		cRunData->Parse();
		cRunData->ReadAssoc(pUnit->pPlayerData->szName, runs);
	}
	runs[runname]++;
	*/
	runcounter[runname]++;	

	if (!Toggles["Run Details On Join"].state) {
		return;
	}
	if (runname.length() > 0) {
		//mp
		PrintText(Orange, "%d games played this session.", nTotalGames);
		PrintText(Orange, "%d \"%s\" games played this session.", runcounter[runname], runname.c_str());
		//PrintText(Orange, "%d \"%s\" games played total.", runs[runname], runname.c_str());
	} else {
		//sp
		PrintText(Orange, "%d games played this session.", nTotalGames);
		PrintText(Orange, "%d single player games played this session.", runcounter[runname]);
		//PrintText(Orange, "%d single player games played on this character.", runs[runname], runname.c_str());
	}
}

int	ScreenInfo::GetPlayerCount() {
	int i = 0;
	for (RosterUnit* pRoster = *p_D2CLIENT_PlayerUnitList; pRoster; pRoster = pRoster->pNext)
		++i;
	return i;
}

string ScreenInfo::SimpleGameName(const string& gameName) {
	std::smatch match;
	if (regex_search(gameName, match, regex("^(.*?)(\\d+)$")) && match.size() == 3) {
		return match.format("$1");
	}
	return gameName;
}

string ScreenInfo::FormatTime(time_t t, const char* format) {
	//stringstream ss;
    struct tm time;
    CHAR szTime[128] = "";
    localtime_s(&time, &t);
    strftime(szTime, sizeof(szTime), format, &time);
	//ss << put_time(std::localtime(&t), format);
	return szTime;// ss.str();
}

bool IsCountable(UnitAny* pUnit) {
	DWORD badMonIds[] = { 153, 266, 271, 338, 359, 561, 327, 328, 340, 341, 342, 343, 344, 524, 525, 560, 562, 563, 564, 565, 566, 570 };
	for (DWORD n : badMonIds)
	{
		if (pUnit->dwTxtFileNo == n)
			return false;
	}
	return true;
}

void ScreenInfo::OnKey(bool up, BYTE key, LPARAM lParam, bool* block) {	
	for (map<string,Toggle>::iterator it = Toggles.begin(); it != Toggles.end(); it++) {
		if (key == (*it).second.toggle) {
			*block = true;
			if (up) {
				(*it).second.state = !(*it).second.state;
			}
			return;
		}
	}
	return;
}


// Right-clicking in the chat console pastes from the clipboard
void ScreenInfo::OnRightClick(bool up, int x, int y, bool* block) {
	if (up)
		return;	

	int left = 130, top = 500, width = 540, height = 42;
	if (D2CLIENT_GetUIState(0x05) && x >= left && x <= (left + width) && y >= top && y <= (top + height)) {
		*block = true;

		if (IsClipboardFormatAvailable(CF_TEXT)) {
			OpenClipboard(NULL);
			HGLOBAL glob = GetClipboardData(CF_TEXT);
			size_t size = GlobalSize(glob);
			char* cbtext = (char *)glob;

			std::vector<INPUT> events;
			char buffer[120] = {0};
			GetLocaleInfo(LOCALE_USER_DEFAULT, LOCALE_ILANGUAGE, buffer, sizeof(buffer));
			HKL hKeyboardLayout = LoadKeyboardLayout(buffer, KLF_ACTIVATE);

			for (unsigned int i = 0; i < size-1; i++) {
				INPUT keyEvent = {0};
				const SHORT Vk = VkKeyScanEx(cbtext[i], hKeyboardLayout);
				const UINT VKey = MapVirtualKey(LOBYTE(Vk), 0);

				if (HIBYTE(Vk) == 1) {  // shift key must be pressed
					ZeroMemory(&keyEvent, sizeof(keyEvent));
					keyEvent.type = INPUT_KEYBOARD;
					keyEvent.ki.dwFlags = KEYEVENTF_SCANCODE;
					keyEvent.ki.wScan = MapVirtualKey(VK_LSHIFT, 0);
					events.push_back(keyEvent);
				}

				ZeroMemory(&keyEvent, sizeof(keyEvent));
				keyEvent.type = INPUT_KEYBOARD;
				keyEvent.ki.dwFlags = KEYEVENTF_SCANCODE;
				keyEvent.ki.wScan = VKey;
				events.push_back(keyEvent);

				ZeroMemory(&keyEvent, sizeof(keyEvent));
				keyEvent.type = INPUT_KEYBOARD;
				keyEvent.ki.dwFlags = KEYEVENTF_SCANCODE | KEYEVENTF_KEYUP;
				keyEvent.ki.wScan = VKey;
				events.push_back(keyEvent);

				if (HIBYTE(Vk) == 1) {  // release shift key
					ZeroMemory(&keyEvent, sizeof(keyEvent));
					keyEvent.type = INPUT_KEYBOARD;
					keyEvent.ki.dwFlags = KEYEVENTF_SCANCODE | KEYEVENTF_KEYUP;
					keyEvent.ki.wScan = MapVirtualKey(VK_LSHIFT, 0);
					events.push_back(keyEvent);
				}
			}
			CloseClipboard();

			if(hKeyboardLayout) {
				UnloadKeyboardLayout(hKeyboardLayout);
			}
			int retval = SendInput(events.size(), &events[0], sizeof(INPUT));
		}
	}
}

void ScreenInfo::OnDraw() {
	int yOffset = 1;
	BnetData* pData = (*p_D2LAUNCH_BnData);
	void *quests = D2CLIENT_GetQuestInfo();
	if (!pData || !quests) {
		return;
	}
	if (mpqH == NULL) {
		mpqH = D2WIN_LoadMpq(5000, "BH.dll", "buffs.mpq", "buffs", 0, 0);
	}
	if (!cellLoaded) {
		cf = D2WIN_LoadCellFile("data\\global\\ui\\spells\\buffs24", 0);
		cellLoaded = true;
	}

	ULONGLONG ticks = BHGetTickCount();
	ULONGLONG ms = ticks - packetTicks;
	if (!ReceivedQuestPacket && packetRequests < 6 && ms > 5000) {
		// Ask for quest information from the server; server will respond with packet 0x52.
		// (In case we inject mid-game and miss the packets sent upon game creation/joining)
		BYTE RequestQuestData[1] = {0x40};
		D2NET_SendPacket(1, 0, RequestQuestData);
		packetTicks = ticks;
		packetRequests++;
	}

	while (!CurrentWarnings.empty()) {
		StateWarning *curr = CurrentWarnings.front();
		if (ticks - curr->startTicks > 5000) {
			CurrentWarnings.pop_front();
			delete curr;
		} else {
			break;
		}
	}

	for (std::deque<StateWarning*>::iterator it = CurrentWarnings.begin(); it != CurrentWarnings.end(); ++it) {
		unsigned int posX = *p_D2CLIENT_ScreenSizeX / 2;
		unsigned int posY = *p_D2CLIENT_ScreenSizeY / 2 + 34 * yOffset++;
		Texthook::Draw(posX, posY, Center, 3, Red, "%s has expired!", (*it)->name.c_str());
	}

	// It's a kludge to peek into other modules for config info, but it just seems silly to
	// create a new UI tab for each module with config parameters.
	if ((*BH::MiscToggles)["Quest Drop Warning"].state) {
		char *bossNames[3] = {"Mephisto", "Diablo", "Baal"};
		int xpac = pData->nCharFlags & PLAYER_TYPE_EXPANSION;
		int doneDuriel = D2COMMON_GetQuestFlag2(quests, THE_SEVEN_TOMBS, QFLAG_REWARD_GRANTED);
		int doneMephisto = D2COMMON_GetQuestFlag2(quests, THE_GUARDIAN, QFLAG_REWARD_GRANTED);
		int doneDiablo = D2COMMON_GetQuestFlag2(quests, TERRORS_END, QFLAG_REWARD_GRANTED);
		int doneBaal = D2COMMON_GetQuestFlag2(quests, EVE_OF_DESTRUCTION, QFLAG_REWARD_GRANTED);
		int startedMephisto = D2COMMON_GetQuestFlag2(quests, THE_GUARDIAN, QFLAG_QUEST_STARTED) | 
			D2COMMON_GetQuestFlag2(quests, THE_GUARDIAN, QFLAG_QUEST_LEAVE_TOWN) |
			D2COMMON_GetQuestFlag2(quests, THE_GUARDIAN, QFLAG_QUEST_ENTER_AREA) |
			D2COMMON_GetQuestFlag2(quests, THE_GUARDIAN, QFLAG_CUSTOM_2) |
			D2COMMON_GetQuestFlag2(quests, THE_GUARDIAN, QFLAG_CUSTOM_3) |
			D2COMMON_GetQuestFlag2(quests, THE_GUARDIAN, QFLAG_CUSTOM_5);
		int startedDiablo = D2COMMON_GetQuestFlag2(quests, TERRORS_END, QFLAG_QUEST_STARTED) | D2COMMON_GetQuestFlag2(quests, TERRORS_END, QFLAG_QUEST_LEAVE_TOWN);
		int startedBaal = D2COMMON_GetQuestFlag2(quests, EVE_OF_DESTRUCTION, QFLAG_QUEST_STARTED) | D2COMMON_GetQuestFlag2(quests, EVE_OF_DESTRUCTION, QFLAG_QUEST_LEAVE_TOWN);

		int warning = -1;
		int CurrentAct = D2CLIENT_GetPlayerUnit()->dwAct;
		if (doneDuriel && startedMephisto && !doneMephisto && !MephistoBlocked && CurrentAct == 2) {
			warning = 0;
		} else if (doneMephisto && startedDiablo && !doneDiablo && !DiabloBlocked && CurrentAct == 3) {
			warning = 1;
		} else if (xpac && doneDiablo && startedBaal && !doneBaal && !BaalBlocked && CurrentAct == 4) {
			warning = 2;
		}
		if (warning >= 0) {
			ms = ticks - warningTicks;
			if (ms > 2000) {
				warningTicks = ticks;
			} else if (ms > 500) {
				Texthook::Draw(*p_D2CLIENT_ScreenSizeX / 2, 30,
					Center, 3, Red, "%s Quest Active", bossNames[warning]);
			}
		}
	}	

	UnitAny* pUnit = D2CLIENT_GetPlayerUnit();
	currentExperience = (DWORD)D2COMMON_GetUnitStat(pUnit, STAT_EXP, 0);
	currentLevel = (int)D2COMMON_GetUnitStat(pUnit, STAT_LEVEL, 0);

	endTimer = ((GetTickCount() - gameTimer) / 1000);
	if (startLevel == 0) {
		startLevel = currentLevel;
		startExperience = currentExperience;
		RecordStartSnapshot();
	}

	char sExp[255] = { 0 };
	double oldPctExp = LevelProgressPct(startExperience, startLevel);
	double pExp = LevelProgressPct(currentExperience, currentLevel);
	currentExpGainPct = pExp - oldPctExp;
	if (currentLevel > startLevel) {
		currentExpGainPct = (100 - oldPctExp) + pExp + ((currentLevel - startLevel) - 1) * 100;
	}
	currentExpPerSecond = endTimer > 0 ? ((__int64)currentExperience - (__int64)startExperience) / (double)endTimer : 0;
	char xpPerSec[32];
	FormattedXPPerSec(xpPerSec, sizeof(xpPerSec), currentExpPerSecond);

	if (Toggles["Experience Meter"].state) {
		sprintf_s(sExp, "%.*f%% (%s%.*f%%) [%s]", (int)expPrecision, pExp,
			currentExpGainPct >= 0 ? "+" : "", (int)expPrecision, currentExpGainPct, xpPerSec);
		const HudBlock::Block meter = PlacedHud::Arrange({ { { HudBlock::Value(sExp) } } }, meterStyle);
		const HudBlock::Metrics metrics = HudStyle::MetricsOf(meterStyle.textSize);
		const int textWidth = meter.size.width - 2 * metrics.padding;
		const int middle = (int)(*p_D2CLIENT_ScreenSizeX / 2) - kMeterLeftOfMiddle;
		const int baseline = (int)*p_D2CLIENT_ScreenSizeY - kMeterBaseline;
		PlacedHud::DrawBlock(meter, middle - textWidth / 2 - metrics.padding,
			baseline - metrics.textHeight - metrics.padding, meterStyle);
	}


	char gameTime[20];
	sprintf_s(gameTime, 20, "%.2d:%.2d:%.2d", endTimer / 3600, (endTimer / 60) % 60, endTimer % 60);

	time_t tTime;
	time(&tTime);
	CHAR szTime[128] = "";
	struct tm time;
	localtime_s(&time, &tTime);
	strftime(szTime, sizeof(szTime), "%I:%M:%S %p", &time);

	// The states are timed first: one that began since the last frame came from
	// a skill the player was using by then.
	TimeStatesBegun(pUnit);
	NoteCast(pUnit, ticks);
	buffTimers.Settle(ticks, IsAlive(pUnit->dwMode));

	if (cf) {
		//dc6 is loaded!		
		if (manageBuffs) {
			//received packet 0xA8 or 0xA9. Change on one of players states.
			for (unsigned int i = 0; i < buffs.size(); i++) {
				int state = D2COMMON_GetUnitState(pUnit, buffs[i]);
				BOOL buffFound = false;
				int pos = 0;				
				for (unsigned j = 0; j < activeBuffs.size(); j++) {
					if (activeBuffs[j].state == buffs[i]) {
						buffFound = true;
						pos = j;
						break;
					}
				}			
				if (state != 0 && !buffFound) {
					//add buff to activeBuffs
					Buff newBuff = {};
					newBuff.state = buffs[i];
					newBuff.index = i;
					if (manageConv && buffs[i] == STATE_CONVICTION) {
						newBuff.isBuff = (int)D2COMMON_GetUnitStat(pUnit, STAT_FIRERESIST, 0) < resTracker ? false : true;
						manageConv = false;
					}
					else {
						newBuff.isBuff = i < kFirstDebuff ? true : false;
					}					
					activeBuffs.push_back(newBuff);
				} else if (state == 0 && buffFound) {
					//remove buff from activeBuffs
					activeBuffs.erase(activeBuffs.begin() + pos);
				}			
			}
			manageBuffs = false;			
		}
		DWORD mouseX = *p_D2CLIENT_MouseX;
		DWORD mouseY = *p_D2CLIENT_MouseY;
		const bool onWindow = Drawing::UI::HasMouse(Drawing::InGame, mouseX, mouseY);
		int screenX = *p_D2CLIENT_ScreenSizeX;
		int screenY = *p_D2CLIENT_ScreenSizeY;
		int buffX = 117;
		int debuffX = screenX - 117 - cf->cells[0]->width;
		int buffY = screenY - 49;
		int debuffY = screenY - 49;
		int totalBuffs = 0;	

		for (unsigned i = 0; i < activeBuffs.size(); i++) {
			if (totalBuffs % 9 == 0 && totalBuffs != 0) {
				buffX = 117;
				buffY -= cf->cells[0]->height + 1;
			}			
			CellContext buffContext = {};
			buffContext.nCellNo = activeBuffs[i].index;
			buffContext.pCellFile = cf;
			unsigned int x = activeBuffs[i].isBuff ? buffX : debuffX;
			unsigned int y = activeBuffs[i].isBuff ? buffY : debuffY;
			int col = activeBuffs[i].isBuff ? 3 : 1; //3=Blue, 1=Red;
			D2GFX_DrawCellContextEx(&buffContext, x, y, -1, DRAW_MODE_NORMAL, col);
			if (buffTimersOn)
				DrawBuffTimer(activeBuffs[i].state, ticks, x, y, cf->cells[0]->width);
			if (!onWindow && mouseX > x && mouseX < x + cf->cells[0]->width && mouseY > y - cf->cells[0]->height && mouseY < y) {
				DrawPopup(buffNames[activeBuffs[i].index], x + cf->cells[0]->width / 2, y - cf->cells[0]->height);
			}
			if (activeBuffs[i].isBuff) {
				buffX += cf->cells[0]->width + 1;
				totalBuffs++;
			}
			else {
				debuffX -= cf->cells[0]->width + 1;				
			}			
		}
		resTracker = (int)D2COMMON_GetUnitStat(pUnit, STAT_FIRERESIST, 0);
	}
	
	// The call to GetLevelName somehow invalidates pUnit. This is only observable in O2 builds. The game
	// will crash when you attempt to open the map (which calls OnAutomapDraw function). We need to get the player unit
	// again after calling this function. It may be a good idea in general not to store the return value of
	// GetPlayerUnit.
	char* level = UnicodeToAnsi(D2CLIENT_GetLevelName(pUnit->pPath->pRoom1->pRoom2->pLevel->dwLevelNo));
	pUnit = D2CLIENT_GetPlayerUnit();
	if (!pUnit) return;

	CHAR szPing[10] = "";
	sprintf_s(szPing, sizeof(szPing), "%d", *p_D2CLIENT_Ping);

	DWORD levelId = pUnit->pPath->pRoom1->pRoom2->pLevel->dwLevelNo;
	LevelsTxt* levelTxt = &(*p_D2COMMON_sgptDataTable)->pLevelsTxt[levelId];
	WORD areaLevel = 0;
	if (pData->nCharFlags & PLAYER_TYPE_EXPANSION) {
		areaLevel = levelTxt->wMonLvlEx[D2CLIENT_GetDifficulty()];
	} else {
		areaLevel = levelTxt->wMonLvl[D2CLIENT_GetDifficulty()];
	}
	for (Room1* room1 = pUnit->pAct->pRoom1; room1; room1 = room1->pRoomNext) {
		for (UnitAny* unit = room1->pUnitFirst; unit; unit = unit->pListNext) {
			if (unit->dwType == UNIT_MONSTER && D2COMMON_GetUnitStat(unit, STAT_LEVEL, 0)) {
				if (!IsCountable(unit)) {
					continue;
				}
				if (unit->dwMode == 12) {
					if (UnitsDead.find(unit->dwUnitId) == UnitsDead.end() && UnitsOverall.find(unit->dwUnitId) != UnitsOverall.end()) {
						UnitsDead[unit->dwUnitId] = 1;
						killscounter["total"]++;
						if (unit->pMonsterData->fChamp)
							killscounter["champ"]++;
						else if (unit->pMonsterData->fBoss)
							killscounter["unique"]++;
					}
				}
				else {
					UnitsOverall[unit->dwUnitId] = 1;
				}
			}
		}
	}

	automap["CURRENTCHARLEVEL"] = to_string(currentLevel);
	automap["CURRENTCHARLEVELPERCENT"] = to_string(static_cast<double>(currentLevel) + (pExp / 100.0));
	automap["CURRENTCHARXPPERCENT"] = to_string(pExp);
	automap["CURRENTCHARXP"] = to_string(currentExperience);
	automap["LEVEL"] = level;
	automap["PING"] = szPing;
	automap["GAMETIME"] = gameTime;
	automap["REALTIME"] = szTime;
	automap["AREALEVEL"] = to_string(areaLevel);
	aPlayerCountAverage[GetPlayerCount() - 1]++;
	automap["TOTALKILLED"] = to_string(killscounter["total"]);
	automap["UNIQUEKILLED"] = to_string(killscounter["unique"]);
	automap["CHAMPKILLED"] = to_string(killscounter["champ"]);

	// Calculate kills per second
	double totalKillsPerSec = endTimer > 0 ? killscounter["total"] / (double)endTimer : 0;
	double uniqueKillsPerSec = endTimer > 0 ? killscounter["unique"] / (double)endTimer : 0;
	double champKillsPerSec = endTimer > 0 ? killscounter["champ"] / (double)endTimer : 0;

	char killsPerSecBuffer[32];
	sprintf_s(killsPerSecBuffer, "%.2f", totalKillsPerSec);
	automap["TOTALKILLSPERSEC"] = killsPerSecBuffer;

	sprintf_s(killsPerSecBuffer, "%.2f", uniqueKillsPerSec);
	automap["UNIQUEKILLSPERSEC"] = killsPerSecBuffer;

	sprintf_s(killsPerSecBuffer, "%.2f", champKillsPerSec);
	automap["CHAMPKILLSPERSEC"] = killsPerSecBuffer;

	// Calculate kills per minute
	double totalKillsPerMin = endTimer > 0 ? (killscounter["total"] * 60.0) / (double)endTimer : 0;
	double uniqueKillsPerMin = endTimer > 0 ? (killscounter["unique"] * 60.0) / (double)endTimer : 0;
	double champKillsPerMin = endTimer > 0 ? (killscounter["champ"] * 60.0) / (double)endTimer : 0;

	char killsPerMinBuffer[32];
	sprintf_s(killsPerMinBuffer, "%.2f", totalKillsPerMin);
	automap["TOTALKILLSPERMIN"] = killsPerMinBuffer;

	sprintf_s(killsPerMinBuffer, "%.2f", uniqueKillsPerMin);
	automap["UNIQUEKILLSPERMIN"] = killsPerMinBuffer;

	sprintf_s(killsPerMinBuffer, "%.2f", champKillsPerMin);
	automap["CHAMPKILLSPERMIN"] = killsPerMinBuffer;

	delete [] level;	

	if (automapLinesDue) {
		automapLinesDue = false;
		DrawAutomapLinesLate();
	}
}

void ScreenInfo::OnOOGDraw() {
	if (cellLoaded) {
		D2WIN_UnloadCellFile(cf);
		cellLoaded = false;
	}
}

void ScreenInfo::FormattedXPPerSec(char* buffer, size_t bufferSize, double xpPerSec) {
	const char* unit = "";
	const double magnitude = fabs(xpPerSec);
	if (magnitude > 1E9) {
		xpPerSec /= 1E9;
		unit = "B";
	}
	else if (magnitude > 1E6) {
		xpPerSec /= 1E6;
		unit = "M";
	}
	else if (magnitude > 1E3) {
		xpPerSec /= 1E3;
		unit = "K";
	}
	sprintf_s(buffer, bufferSize, "%s%.2f%s/s", xpPerSec >= 0 ? "+" : "", xpPerSec, unit);
}

// The start-of-game tokens. Written again if the snapshot they describe is
// captured late, so a run tracker is never handed the zeroes that StartGame
// reads when the player's stats are not populated yet.
void ScreenInfo::RecordStartSnapshot() {
	const double startPctExp = LevelProgressPct(startExperience, startLevel);
	automap["CHARLEVEL"] = to_string(startLevel);
	automap["CHARLEVELPERCENT"] = to_string(static_cast<double>(startLevel) + (startPctExp / 100.0));
	automap["CHARXPPERCENT"] = to_string(startPctExp);
	automap["CHARXP"] = to_string(startExperience);
}

std::string ScreenInfo::ReplaceAutomapTokens(std::string& v) {
	std::string result;
	result.assign(v.c_str());

	for (auto const& am : automap) {
		if (result.find("%" + am.first + "%") == string::npos)
			continue;
		if (am.second.length() == 0)
			result.replace(result.find("%" + am.first + "%"), am.first.length() + 2, "");
		else
			result.replace(result.find("%" + am.first + "%"), am.first.length() + 2, am.second);
	}
	return result;
}

// While D2GL has a minimap it draws text in the automap's pass in a font and a
// place of its own, so customized lines are drawn after that pass is over.
void ScreenInfo::OnAutomapDraw() {
	if (!automapCustomized) {
		DrawPlainAutomapLines();
		return;
	}
	if (D2gl::HasMinimap()) {
		automapLinesDue = true;
		return;
	}
	DrawAutomapLines(AutomapCorner::Neighbours(), automapStyle);
}

void ScreenInfo::DrawPlainAutomapLines() {
	int y = kPlainLinesTop + (BH::cGuardLoaded ? kPlainLineHeight : 0);
	for (const string& text : AutomapLines()) {
		Texthook::Draw(*p_D2CLIENT_ScreenSizeX - kPlainLinesRight, y, Right, 0, Gold, "%s",
			text.c_str());
		y += kPlainLineHeight;
	}
}

// The lines that have something to say, with their tokens filled in.
vector<string> ScreenInfo::AutomapLines() {
	vector<string> lines;
	for (string& line : automapInfo) {
		const string text = ReplaceAutomapTokens(line);
		if (text.length() > 0)
			lines.push_back(text);
	}
	return lines;
}

// With the automap closed, D2GL has the automap's pass drawn for its minimap,
// and shows the lines with it.
void ScreenInfo::DrawAutomapLinesLate() {
	const DWORD panels = *p_D2CLIENT_PanelsOpen;
	const bool automapOpen = *p_D2CLIENT_AutomapOn != 0;
	const bool hdText = D2gl::DrawsHdText();
	if (automapOpen ? (panels & kRightPanelOpen) != 0 : panels != 0 || !hdText)
		return;

	AutomapCorner::Neighbours neighbours;
	neighbours.clock = hdText;
	neighbours.minimap = !automapOpen && !D2CLIENT_GetUIState(UI_ESCMENU_MAIN) &&
		!D2CLIENT_GetUIState(UI_HOTKEY_CONFIG);
	if (neighbours.minimap) {
		const D2gl::Minimap setup = D2gl::MinimapSetup();
		neighbours.overMinimap = setup.textOver;
		neighbours.minimapHeight = setup.height;
	}
	HudStyle::Style style = automapStyle;
	style.minimapFont = automapMinimapFont && hdText;
	DrawAutomapLines(neighbours, style);
}

void ScreenInfo::DrawAutomapLines(AutomapCorner::Neighbours neighbours,
		const HudStyle::Style& style) {
	neighbours.cGuard = BH::cGuardLoaded;

	// Figures in one column, which stand against its right edge. The game draws a
	// line's own colour codes over the colour the line is given.
	HudBlock::Section lines;
	for (const string& text : AutomapLines())
		lines.push_back({ HudBlock::Value(text) });

	const HudBlock::Block block = PlacedHud::Arrange({ lines }, style);
	const int padding = HudStyle::MetricsOf(style.textSize).padding;
	const HudBlock::Point at = AutomapCorner::PlaceOf(block.size, padding,
		style.background > 0, (int)*p_D2CLIENT_ScreenSizeX, neighbours);
	PlacedHud::DrawBlock(block, at.x, at.y, style);
}

void ScreenInfo::AddDrop(UnitAny* pItem) {
	ScreenInfo::AddDrop(GetItemName(pItem), pItem->pItemPath->dwPosX, pItem->pItemPath->dwPosY);
}

void ScreenInfo::AddDrop(const string& name, unsigned int x, unsigned int y) {
	size_t h = 0;
	hash_combine(h, hash<string>{}(name));
	hash_combine(h, hash<long>{}(x << 8 | y));
	BH::drops[h] = name;
}

void ScreenInfo::OnGamePacketRecv(BYTE* packet, bool* block) {
	UnitAny* pUnit = D2CLIENT_GetPlayerUnit();

	// 0x29 and 0x52 tell us which quests are blocked for us because they were
	// completed by the player who created the game. Packet 29 is sent at game
	// startup and quest events; likewise with packet 52, but also we can trigger
	// packet 52 by sending the server packet 40.

	// 0xA8 and 0xA9 are received when effects (e.g. battle orders) begin or end
	// on players.

	switch (packet[0])
	{
	case 0x29:
		{
			// The packet consists of two-byte pairs for each of the 41 quests,
			// starting at the third byte. The high bit of the first byte in the pair
			// (corresponding to QFLAG_QUEST_COMPLETED_BEFORE) is always set when the
			// quest was previously completed. QFLAG_PRIMARY_GOAL_ACHIEVED is often
			// set as well.
			// Packet received at game start, and upon talking to quest NPCs.
			int packetLen = 97;
			MephistoBlocked = (packet[2 + (THE_GUARDIAN * 2)] & 0x80) > 0;
			DiabloBlocked = (packet[2 + (TERRORS_END * 2)] & 0x80) > 0;
			BaalBlocked = (packet[2 + (EVE_OF_DESTRUCTION * 2)] & 0x80) > 0;
			ReceivedQuestPacket = true;  // fixme: want this here?
			break;

			// TODO: does it get cleared when quest completed while we are in game in different act?
		}
	case 0x52:
		{
			// We have one byte for each of the 41 quests: zero if the quest is blocked,
			// and nonzero if we can complete it.
			// Packet received upon opening quest log, and after sending 0x40 to server.
			int packetLen = 42;
			MephistoBlocked = packet[1 + THE_GUARDIAN] == 0;
			DiabloBlocked = packet[1 + TERRORS_END] == 0;
			BaalBlocked = packet[1 + EVE_OF_DESTRUCTION] == 0;
			ReceivedQuestPacket = true;
			break;
		}
	case 0x5D:
		{
			// Packet received when there is a change (progress) in one of the quests,
			// we send packet 0x40 which triggers the server to send us packet 0x52 
			// containing the updated information on quest changes.
			BYTE RequestQuestData[1] = { 0x40 };
			D2NET_SendPacket(1, 0, RequestQuestData);
			break;
		}

	case 0xA8:
		{
	    	// Packet received when the character begins a new state (i.e. buff/effect received).
			//BYTE unitType = packet[1];
			//DWORD unitId = *(DWORD*)&packet[2];
			//BYTE packetLen = packet[6];
			DWORD state = packet[7];
			//DWORD effects = packet[8];
			//DWORD me = pUnit ? pUnit->dwUnitId : 0;
			if (state == 28) {
				manageConv = true;
			}
			// The game has not read the packet yet, so the state's stats, which
			// say where it came from, are not on the player until the next frame.
			if (packet[1] == UNIT_PLAYER && pUnit && *(DWORD*)&packet[2] == pUnit->dwUnitId) {
				const ULONGLONG now = BHGetTickCount();
				if (!D2COMMON_GetUnitState(pUnit, state))
					buffTimers.NewState(now);
				statesBegun.push_back({ (BYTE)state, now });
			}
			manageBuffs = true;
			break;
		}
	case 0xA9:
		{
			// Packet received when the character ends a state (i.e. buff runs out).
			BYTE unitType = packet[1];
			DWORD unitId = *(DWORD*)&packet[2];
			DWORD state = packet[6];
			DWORD me = pUnit ? pUnit->dwUnitId : 0;
			if (unitType == UNIT_PLAYER && unitId == me) {
				if (SkillWarningMap.find(state) != SkillWarningMap.end()) {
					CurrentWarnings.push_back(new StateWarning(SkillWarningMap[state], BHGetTickCount()));
				}
				// One that began and ended between two frames is over with.
				statesBegun.erase(std::remove_if(statesBegun.begin(), statesBegun.end(),
					[state](const StateBegun& begun) { return begun.state == state; }),
					statesBegun.end());
				buffTimers.End(state, BHGetTickCount());
			}
			manageBuffs = true;
			break;
		}
	default:
		break;
	}
	return;
}

void ScreenInfo::OnGameExit() {
	__int64 xpGained = (__int64)currentExperience - (__int64)startExperience;
	double lastExpGainPct = currentExpGainPct;
	double lastExpPerSecond = currentExpPerSecond;
	int lastGameLength = endTimer;

	char buffer[128];

	// A game that lost experience, or gained none, gives nothing to project the
	// next level off.
	if (xpGained > 0 && currentLevel >= 1 && currentLevel < MAX_CHAR_LEVEL) {
		double gamesToLevel = ((__int64)ExpByLevel[currentLevel] - (__int64)currentExperience) / (double)xpGained;
		if (gamesToLevel < 0.0)
			gamesToLevel = 0.0;
		double secondsToLevel = gamesToLevel * lastGameLength;
		if (secondsToLevel > 359999.0)
			secondsToLevel = 359999.0;
		int timeToLevel = (int)secondsToLevel;

		sprintf_s(buffer, sizeof(buffer), "%.2f", gamesToLevel);
		szGamesToLevel = string(buffer);

		sprintf_s(buffer, sizeof(buffer), "%d:%.2d:%.2d", timeToLevel / 3600, (timeToLevel / 60) % 60, timeToLevel % 60);
		szTimeToLevel = string(buffer);
	} else {
		szGamesToLevel = "";
		szTimeToLevel = "";
	}

	sprintf_s(buffer, sizeof(buffer), "%s%00.3f%%", lastExpGainPct >= 0 ? "+" : "", lastExpGainPct);
	szLastXpGainPer = string(buffer);

	FormattedXPPerSec(buffer, sizeof(buffer), lastExpPerSecond);
	szLastXpPerSec = string(buffer);

	sprintf_s(buffer, sizeof(buffer), "%.2d:%.2d:%.2d", lastGameLength / 3600, (lastGameLength / 60) % 60, lastGameLength % 60);
	szLastGameTime = string(buffer);

	// Calculate last kills per second
	double lastTotalKillsPerSec = lastGameLength > 0 ? killscounter["total"] / (double)lastGameLength : 0;
	double lastUniqueKillsPerSec = lastGameLength > 0 ? killscounter["unique"] / (double)lastGameLength : 0;
	double lastChampKillsPerSec = lastGameLength > 0 ? killscounter["champ"] / (double)lastGameLength : 0;

	sprintf_s(buffer, sizeof(buffer), "%.2f", lastTotalKillsPerSec);
	szLastTotalKillsPerSec = string(buffer);

	sprintf_s(buffer, sizeof(buffer), "%.2f", lastUniqueKillsPerSec);
	szLastUniqueKillsPerSec = string(buffer);

	sprintf_s(buffer, sizeof(buffer), "%.2f", lastChampKillsPerSec);
	szLastChampKillsPerSec = string(buffer);

	// Calculate last kills per minute
	double lastTotalKillsPerMin = lastGameLength > 0 ? (killscounter["total"] * 60.0) / (double)lastGameLength : 0;
	double lastUniqueKillsPerMin = lastGameLength > 0 ? (killscounter["unique"] * 60.0) / (double)lastGameLength : 0;
	double lastChampKillsPerMin = lastGameLength > 0 ? (killscounter["champ"] * 60.0) / (double)lastGameLength : 0;

	sprintf_s(buffer, sizeof(buffer), "%.2f", lastTotalKillsPerMin);
	szLastTotalKillsPerMin = string(buffer);

	sprintf_s(buffer, sizeof(buffer), "%.2f", lastUniqueKillsPerMin);
	szLastUniqueKillsPerMin = string(buffer);

	sprintf_s(buffer, sizeof(buffer), "%.2f", lastChampKillsPerMin);
	szLastChampKillsPerMin = string(buffer);

	const string delimiter = ", ";
	string drops = accumulate(BH::drops.begin(), BH::drops.end(), string(),
	[delimiter](const string& s, const pair<const size_t, string>& p) {
		return s + (s.empty() ? string() : delimiter) + p.second;
	});
	BH::drops.clear();

	drops = regex_replace(drops, regex("\xFF" "c."), "");
	drops = regex_replace(drops, regex("\n"), " ");

	automap["GAMESTOLVL"] = szGamesToLevel;
	automap["TIMETOLVL"] = szTimeToLevel;
	automap["LASTXPGAINED"] = to_string(xpGained);
	automap["LASTXPPERCENTGAINED"] = szLastXpGainPer;
	automap["LASTXPPERSEC"] = szLastXpPerSec;
	automap["LASTXPPERSECLONG"] = to_string(lastExpPerSecond);
	automap["LASTGAMETIME"] = szLastGameTime;
	automap["LASTGAMETIMESEC"] = to_string(lastGameLength);
	automap["LASTTOTALKILLSPERSEC"] = szLastTotalKillsPerSec;
	automap["LASTUNIQUEKILLSPERSEC"] = szLastUniqueKillsPerSec;
	automap["LASTCHAMPKILLSPERSEC"] = szLastChampKillsPerSec;
	automap["LASTTOTALKILLSPERMIN"] = szLastTotalKillsPerMin;
	automap["LASTUNIQUEKILLSPERMIN"] = szLastUniqueKillsPerMin;
	automap["LASTCHAMPKILLSPERMIN"] = szLastChampKillsPerMin;
	automap["DROPS"] = regex_replace(drops, regex("\xFF" "c."), "");

	int idx = 0;
	for (int i = 0; i < 8; i++) {
		if (aPlayerCountAverage[i] > aPlayerCountAverage[idx]) {
			idx = i;
		}
	}
	automap["AVGPLAYERCOUNT"] = to_string(idx + 1);

	MephistoBlocked = false;
	DiabloBlocked = false;
	BaalBlocked = false;
	ReceivedQuestPacket = false;

	if (Toggles["Save Run Details"].state) {
		WriteRunTrackerData();
	}	
	/*
	cRunData->Write();
	delete cRunData;
	*/
}

void ScreenInfo::WriteRunTrackerData() {
	namespace fs = std::filesystem;
	fs::path path(ReplaceAutomapTokens(szSavePath));
	bool exist = fs::exists(path);

	fs::create_directories(path.parent_path());

	std::ofstream os;
	os.open(path, std::ios_base::app);
	if (os.fail()) {
		bFailedToWrite = true;
		return;
	}
	if (!exist) {
		os << ReplaceAutomapTokens(szColumnHeader) << endl; 
	}
	os << ReplaceAutomapTokens(szColumnData) << endl;
}

bool ScreenInfo::IsBuff(BYTE state) const {
	const auto icon = std::find(buffs.begin(), buffs.end(), state);
	return icon != buffs.end() && (unsigned int)(icon - buffs.begin()) < kFirstDebuff;
}

void ScreenInfo::NoteCast(UnitAny* player, ULONGLONG now) {
	Skill* used = player->pInfo ? player->pInfo->pUsedSkill : NULL;
	if (!used || !used->pSkillInfo || !IsUsingSkill(player->dwMode))
		return;
	lastCast.skill = used->pSkillInfo->wSkillId;
	lastCast.level = D2COMMON_GetSkillLevel(player, used, TRUE);
	lastCast.seenAt = now;
	lastCast.seen = true;
}

void ScreenInfo::TimeStatesBegun(UnitAny* player) {
	for (const StateBegun& begun : statesBegun) {
		BuffTimer::Origin origin;
		const bool sent = OriginOf(player, begun.state, &origin);
		const bool cast = BuffTimer::CameFrom(lastCast, begun.at) &&
			Gives(lastCast.skill, begun.state) && (!sent || origin.skill == lastCast.skill);
		BuffTimer::WarCry cry;
		if (cast) {
			// The level is the server's where it sent one: it is the server that
			// works out how long the state lasts.
			buffTimers.Begin(begun.state, begun.at,
				FramesOf(player, lastCast.skill, sent ? origin.level : lastCast.level));
		} else if (!sent || !Gives(origin.skill, begun.state)) {
			buffTimers.BeginUntimed(begun.state);
		} else if (WarCryOf(origin.skill, &cry)) {
			// A war cry lasts as long as its giver's points make it.
			buffTimers.BeginGuessed(begun.state, begun.at, origin, FramesFromOther(player, origin));
		} else {
			buffTimers.Begin(begun.state, begun.at, FramesFromOther(player, origin));
		}
	}
	statesBegun.clear();
}

// The icon is drawn up from x, y, its bottom left corner.
void ScreenInfo::DrawBuffTimer(BYTE state, ULONGLONG now, int x, int y, int width) {
	unsigned long long left = 0;
	if (!buffTimers.Remaining(state, now, &left))
		return;
	// A buff lasts its time out. A curse can be lifted before then.
	const bool lasts = IsBuff(state);
	const int top = y - kTimerBandHeight;
	Boxhook::Draw(x, top, width, kTimerBandHeight, Tokens::Fill::Base, BTOneFourth);
	const TextColor color = lasts ?Tokens::Text::Body : Tokens::Text::Muted;
	const std::string label = BuffTimer::Label(left);
	const size_t colon = label.find(':');
	if (colon == std::string::npos || D2gl::DrawsHdText()) {
		Texthook::Draw(x + width / 2, top + 1, Center, Tokens::Type::Caption, color, label);
		return;
	}

	// The game's own caption font draws a colon too dark to read, so its two
	// dots are drawn here, in the room the glyph takes.
	const std::string minutes = label.substr(0, colon);
	const std::string seconds = label.substr(colon + 1);
	const int minutesWidth = Texthook::GetTextSize(minutes, Tokens::Type::Caption).x;
	const int secondsWidth = Texthook::GetTextSize(seconds, Tokens::Type::Caption).x;
	const int textLeft = x + (width - (minutesWidth + kTimerColonWidth + secondsWidth)) / 2;
	const int dots = textLeft + minutesWidth + kTimerDotGap;
	const int dotColor = lasts ?Tokens::Fill::Lit : kTimerMutedDot;
	Texthook::Draw(textLeft, top + 1, None, Tokens::Type::Caption, color, minutes);
	Boxhook::Draw(dots, top + 2, kTimerDotWidth, 1, dotColor, BTNormal);
	Boxhook::Draw(dots, top + 5, kTimerDotWidth, 1, dotColor, BTNormal);
	Texthook::Draw(textLeft + minutesWidth + kTimerColonWidth, top + 1, None, Tokens::Type::Caption,
		color, seconds);
}

void ScreenInfo::DrawPopup(wchar_t* buffName, int x, int y) {	
	int textWidth = D2WIN_GetTextWidth(buffName);
	D2WIN_DrawRectText(buffName, x - textWidth / 2, y - 2, White, DRAW_MODE_ALPHA_50, White);
}

vector<wstring> ScreenInfo::strBreakApart(wstring str, wchar_t delimiter) {
	wstring temp;
	vector<wstring> parts;
	wstringstream wss(str);
	while (getline(wss, temp, delimiter))
		parts.push_back(temp);

	return parts;
}

// The states players can receive via packets 0xA8/0xA9
StateCode StateCodes[] = {
	{"NONE", 0},
	{"FREEZE", 1},
	{"POISON", 2},
	{"RESISTFIRE", 3},
	{"RESISTCOLD", 4},
	{"RESISTLIGHT", 5},
	{"RESISTMAGIC", 6},
	{"PLAYERBODY", 7},
	{"RESISTALL", 8},
	{"AMPLIFYDAMAGE", 9},
	{"FROZENARMOR", 10},
	{"COLD", 11},
	{"INFERNO", 12},
	{"BLAZE", 13},
	{"BONEARMOR", 14},
	{"CONCENTRATE", 15},
	{"ENCHANT", 16},
	{"INNERSIGHT", 17},
	{"SKILL_MOVE", 18},
	{"WEAKEN", 19},
	{"CHILLINGARMOR", 20},
	{"STUNNED", 21},
	{"SPIDERLAY", 22},
	{"DIMVISION", 23},
	{"SLOWED", 24},
	{"FETISHAURA", 25},
	{"SHOUT", 26},
	{"TAUNT", 27},
	{"CONVICTION", 28},
	{"CONVICTED", 29},
	{"ENERGYSHIELD", 30},
	{"VENOMCLAWS", 31},
	{"BATTLEORDERS", 32},
	{"MIGHT", 33},
	{"PRAYER", 34},
	{"HOLYFIRE", 35},
	{"THORNS", 36},
	{"DEFIANCE", 37},
	{"THUNDERSTORM", 38},
	{"LIGHTNINGBOLT", 39},
	{"BLESSEDAIM", 40},
	{"STAMINA", 41},
	{"CONCENTRATION", 42},
	{"HOLYWIND", 43},
	{"HOLYWINDCOLD", 44},
	{"CLEANSING", 45},
	{"HOLYSHOCK", 46},
	{"SANCTUARY", 47},
	{"MEDITATION", 48},
	{"FANATICISM", 49},
	{"REDEMPTION", 50},
	{"BATTLECOMMAND", 51},
	{"PREVENTHEAL", 52},
	{"CONVERSION", 53},
	{"UNINTERRUPTABLE", 54},
	{"IRONMAIDEN", 55},
	{"TERROR", 56},
	{"ATTRACT", 57},
	{"LIFETAP", 58},
	{"CONFUSE", 59},
	{"DECREPIFY", 60},
	{"LOWERRESIST", 61},
	{"OPENWOUNDS", 62},
	{"DOPPLEZON", 63},
	{"CRITICALSTRIKE", 64},
	{"DODGE", 65},
	{"AVOID", 66},
	{"PENETRATE", 67},
	{"EVADE", 68},
	{"PIERCE", 69},
	{"WARMTH", 70},
	{"FIREMASTERY", 71},
	{"LIGHTNINGMASTERY", 72},
	{"COLDMASTERY", 73},
	{"SWORDMASTERY", 74},
	{"AXEMASTERY", 75},
	{"MACEMASTERY", 76},
	{"POLEARMMASTERY", 77},
	{"THROWINGMASTERY", 78},
	{"SPEARMASTERY", 79},
	{"INCREASEDSTAMINA", 80},
	{"IRONSKIN", 81},
	{"INCREASEDSPEED", 82},
	{"NATURALRESISTANCE", 83},
	{"FINGERMAGECURSE", 84},
	{"NOMANAREGEN", 85},
	{"JUSTHIT", 86},
	{"SLOWMISSILES", 87},
	{"SHIVERARMOR", 88},
	{"BATTLECRY", 89},
	{"BLUE", 90},
	{"RED", 91},
	{"DEATH_DELAY", 92},
	{"VALKYRIE", 93},
	{"FRENZY", 94},
	{"BERSERK", 95},
	{"REVIVE", 96},
	{"ITEMFULLSET", 97},
	{"SOURCEUNIT", 98},
	{"REDEEMED", 99},
	{"HEALTHPOT", 100},
	{"HOLYSHIELD", 101},
	{"JUST_PORTALED", 102},
	{"MONFRENZY", 103},
	{"CORPSE_NODRAW", 104},
	{"ALIGNMENT", 105},
	{"MANAPOT", 106},
	{"SHATTER", 107},
	{"SYNC_WARPED", 108},
	{"CONVERSION_SAVE", 109},
	{"PREGNANT", 110},
	{"111", 111},
	{"RABIES", 112},
	{"DEFENSE_CURSE", 113},
	{"BLOOD_MANA", 114},
	{"BURNING", 115},
	{"DRAGONFLIGHT", 116},
	{"MAUL", 117},
	{"CORPSE_NOSELECT", 118},
	{"SHADOWWARRIOR", 119},
	{"FERALRAGE", 120},
	{"SKILLDELAY", 121},
	{"PROGRESSIVE_DAMAGE", 122},
	{"PROGRESSIVE_STEAL", 123},
	{"PROGRESSIVE_OTHER", 124},
	{"PROGRESSIVE_FIRE", 125},
	{"PROGRESSIVE_COLD", 126},
	{"PROGRESSIVE_LIGHTNING", 127},
	{"SHRINE_ARMOR", 128},
	{"SHRINE_COMBAT", 129},
	{"SHRINE_RESIST_LIGHTNING", 130},
	{"SHRINE_RESIST_FIRE", 131},
	{"SHRINE_RESIST_COLD", 132},
	{"SHRINE_RESIST_POISON", 133},
	{"SHRINE_SKILL", 134},
	{"SHRINE_MANA_REGEN", 135},
	{"SHRINE_STAMINA", 136},
	{"SHRINE_EXPERIENCE", 137},
	{"FENRIS_RAGE", 138},
	{"WOLF", 139},
	{"BEAR", 140},
	{"BLOODLUST", 141},
	{"CHANGECLASS", 142},
	{"ATTACHED", 143},
	{"HURRICANE", 144},
	{"ARMAGEDDON", 145},
	{"INVIS", 146},
	{"BARBS", 147},
	{"WOLVERINE", 148},
	{"OAKSAGE", 149},
	{"VINE_BEAST", 150},
	{"CYCLONEARMOR", 151},
	{"CLAWMASTERY", 152},
	{"CLOAK_OF_SHADOWS", 153},
	{"RECYCLED", 154},
	{"WEAPONBLOCK", 155},
	{"CLOAKED", 156},
	{"QUICKNESS", 157},
	{"BLADESHIELD", 158},
	{"FADE", 159}
};

DWORD ExpByLevel[] = {
	0,
	500,
	1500,
	3750,
	7875,
	14175,
	22680,
	32886,
	44396,
	57715,
	72144,
	90180,
	112725,
	140906,
	176132,
	220165,
	275207,
	344008,
	430010,
	537513,
	671891,
	839864,
	1049830,
	1312287,
	1640359,
	2050449,
	2563061,
	3203826,
	3902260,
	4663553,
	5493363,
	6397855,
	7383752,
	8458379,
	9629723,
	10906488,
	12298162,
	13815086,
	15468534,
	17270791,
	19235252,
	21376515,
	23710491,
	26254525,
	29027522,
	32050088,
	35344686,
	38935798,
	42850109,
	47116709,
	51767302,
	56836449,
	62361819,
	68384473,
	74949165,
	82104680,
	89904191,
	98405658,
	107672256,
	117772849,
	128782495,
	140783010,
	153863570,
	168121381,
	183662396,
	200602101,
	219066380,
	239192444,
	261129853,
	285041630,
	311105466,
	339515048,
	370481492,
	404234916,
	441026148,
	481128591,
	524840254,
	572485967,
	624419793,
	681027665,
	742730244,
	809986056,
	883294891,
	963201521,
	1050299747,
	1145236814,
	1248718217,
	1361512946,
	1484459201,
	1618470619,
	1764543065,
	1923762030,
	2097310703,
	2286478756,
	2492671933,
	2717422497,
	2962400612,
	3229426756,
	3520485254,
	3837739017,
	4294967295
};

StateCode GetStateCode(unsigned int nKey) {
	for (int n = 0; n < (sizeof(StateCodes) / sizeof(StateCodes[0])); n++) {
		if (nKey == StateCodes[n].value) {
			return StateCodes[n];
		}
	}
	return StateCodes[0];
}
StateCode GetStateCode(const char* name) {
	for (int n = 0; n < (sizeof(StateCodes) / sizeof(StateCodes[0])); n++) {
		if (!_stricmp(name, StateCodes[n].name.c_str())) {
			return StateCodes[n];
		}
	}
	return StateCodes[0];
}