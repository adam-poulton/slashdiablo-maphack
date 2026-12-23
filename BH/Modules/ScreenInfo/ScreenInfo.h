#pragma once
#include "../../D2Structs.h"
#include "../Module.h"
#include "../../Config.h"
#include "../../Drawing.h"
#include "../Tracking/HudStyle.h"
#include "AutomapCorner.h"
#include "BuffTimer.h"
#include <atomic>
#include <deque>

struct StateCode {
	std::string name;
	unsigned int value;
};

struct StateWarning {
	std::string name;
	ULONGLONG startTicks;
	StateWarning(string n, ULONGLONG ticks) : name(n), startTicks(ticks) {}
};

struct Buff {
	BYTE state;
	int index;
	BOOL isBuff;
};

struct StateBegun {
	BYTE state;
	ULONGLONG at;
};

class ScreenInfo : public Module {
	private:
		map<string, string> SkillWarnings;
		std::vector<std::string> automapInfo;
		std::map<DWORD, string> SkillWarningMap;
		std::deque<StateWarning*> CurrentWarnings;
		Drawing::Texthook* bhText;
		Drawing::Texthook* mpqVersionText;
		Drawing::Texthook* d2VersionText;
		DWORD gameTimer;
		DWORD endTimer;		

		int packetRequests;
		ULONGLONG warningTicks;
		ULONGLONG packetTicks;
		bool MephistoBlocked;
		bool DiabloBlocked;
		bool BaalBlocked;
		bool ReceivedQuestPacket;
		DWORD startExperience;
		int startLevel;
		string currentPlayer;
		DWORD currentExperience;
		int currentLevel;
		double currentExpGainPct;
		double currentExpPerSecond;
		char* currentExpPerSecondUnit;

		// used to keep track of runs over the course of a season. example cfg would look like:
		/*
		BoBarb[quickcs]: 250
		BoBarb[quickbaal]: 170
		BoBarb[mf]: 500
		*/
		//Config* cRunData;
		bool bFailedToWrite = false;
		int nTotalGames;
		string szGamesToLevel;
		string szTimeToLevel;
		string szLastXpGainPer;
		string szLastXpPerSec;
		string szLastGameTime;
		string szLastTotalKillsPerSec;
		string szLastUniqueKillsPerSec;
		string szLastChampKillsPerSec;
		string szLastTotalKillsPerMin;
		string szLastUniqueKillsPerMin;
		string szLastChampKillsPerMin;
		int aPlayerCountAverage[8];

		string szSavePath;
		string szColumnHeader;
		string szColumnData;

		map<string, string> automap;
		map<string, int> runcounter;
		map<string, int> killscounter;
		map<DWORD, int> UnitsOverall;
		map<DWORD, int> UnitsDead;
		vector<pair<string, string>> runDetailsColumns;
		map<string, unsigned int> runs;

		// Set by OnGameJoin(), which runs on BH's own thread, and acted on by the
		// loop.
		std::atomic<bool> joined{ false };
		void StartGame();

		// The automap was drawn this frame, and its lines are still to be.
		bool automapLinesDue = false;
		vector<string> AutomapLines();
		void DrawPlainAutomapLines();
		void DrawAutomapLinesLate();
		void DrawAutomapLines(AutomapCorner::Neighbours neighbours,
			const HudStyle::Style& style);

		string SimpleGameName(const string& gameName);
		int	GetPlayerCount();
		void FormattedXPPerSec(char* buffer, size_t bufferSize, double xpPerSec);
		string FormatTime(time_t t, const char* format);
		CellFile* cf;
		void* mpqH;
		BOOL manageBuffs;
		BOOL manageConv;
		int resTracker;
		BOOL cellLoaded;
		vector<Buff> activeBuffs;
		vector<BYTE> buffs;
		vector<wchar_t*> buffNames;

		// The states the server has said began on the player, which the game has
		// yet to act on, the skill the player was last seen using, and how long
		// each state has left.
		vector<StateBegun> statesBegun;
		BuffTimer::Cast lastCast;
		BuffTimer::Timers buffTimers;
		bool IsBuff(BYTE state) const;
		void NoteCast(UnitAny* player, ULONGLONG now);
		void TimeStatesBegun(UnitAny* player);
		void DrawBuffTimer(BYTE state, ULONGLONG now, int x, int y, int width);
	public:
		static map<std::string, Toggle> Toggles;

		ScreenInfo() :
			Module("Screen Info"), warningTicks(BHGetTickCount()), packetRequests(0),
			MephistoBlocked(false), DiabloBlocked(false), BaalBlocked(false), ReceivedQuestPacket(false),
			startExperience(0), startLevel(0), mpqH(NULL), cf(NULL), cellLoaded(false) {};

		void OnLoad();
		void LoadConfig();
		void OnKey(bool up, BYTE key, LPARAM lParam, bool* block);
		void OnGameJoin();
		void OnGameExit();
		void OnLoop();
	
		void OnRightClick(bool up, int x, int y, bool* block);
		void OnDraw();
		void OnOOGDraw();
		void OnAutomapDraw();
		void OnGamePacketRecv(BYTE* packet, bool *block);

		void RecordStartSnapshot();
		std::string ReplaceAutomapTokens(std::string& v);		

		// A token another module keeps, for AutomapInfo lines and run tracker
		// columns to name as they do this module's own. Called on the game's
		// thread, which is the one the tokens are replaced on.
		void SetAutomapToken(const std::string& name, const std::string& value) { automap[name] = value; }
		void WriteRunTrackerData();
		void DrawPopup(wchar_t* buffName, int x, int y);
		vector<wstring> strBreakApart(wstring str, wchar_t delimiter);

		static void AddDrop(UnitAny* item);
		static void AddDrop(const string& name, unsigned int x, unsigned int y);
};

StateCode GetStateCode(unsigned int nKey);
StateCode GetStateCode(const char* name);
DWORD ExpByLevel[];