#pragma once
#include <atomic>
#include <set>
#include <tuple>
#include "../../D2Structs.h"
#include "../Module.h"
#include "../../Config.h"
#include "../../Drawing.h"
#include "../../Drawing/MapIcon/MapIconStyle.h"
#include "ChestKind.h"
#include "MonsterMarks.h"
#include "RevealPlan.h"
#include "ShrineMarks.h"
#include "Townsfolk.h"

enum MaphackReveal {
	MaphackRevealGame = 0,
	MaphackRevealAct,
	MaphackRevealLevel
};

// An exit: the level it leads to, where it stands, and the automap layer of the
// level it is in.
struct LevelList {
	unsigned int levelId;
	unsigned int x, y, layer;
};

struct BaseSkill {
	WORD Skill;
	BYTE Level;
};

// Where the level says a super chest stands, for marking it before the room it is
// in has been loaded. A live chest within reach of it is the chest itself, and
// is marked in its place.
struct SuperChestAnchor {
	ChestKind::Point position;
	bool matched;		// a closed chest within reach was seen this time round
	bool sawOpened;		// an opened one was
};

class Maphack : public Module {
	private:
		int monsterResistanceThreshold;
		int lkLinesColor;	// read only to start the super chest line from
		unsigned int experienceRangeColor;
		unsigned int experienceRangeOpacity;
		unsigned int roomFrontierColor;
		unsigned int roomFrontierOpacity;
		int automapOffsetX, automapOffsetY;
		bool automapOriginPatched;
		unsigned int revealType;

		// What this game's automap has had revealed, and whether what is revealed
		// as a game starts has been.
		RevealPlan::Ledger revealed;
		bool revealedAhead;

		// The maps the player has chosen to have revealed as a game starts, as
		// SettingsSet.h writes them, by their first levels; and the maps there
		// are to choose, empty until the game's tables are in.
		std::string revealAhead;
		std::vector<RevealPlan::Map> maps;

		// A menu has been drawn since the game loop last ran, so the game the
		// loop next runs in is a new one. Both are on the game's own thread,
		// where OnGameJoin() is not and arrives after the loop has started.
		bool betweenGames;
		std::map<string, unsigned int> TextColorMap; 
		std::map<string, unsigned int> missileColors;
		std::map<string, unsigned int> missileOpacities;
		std::vector<LevelList> automapLevels;

		// What BH_settings.cfg says of monsters, read only to start the Forge's
		// markers from: the colour of each rank, and the rest as the rules
		// they amount to.
		std::map<string, unsigned int> monsterColors;
		std::map<string, string> legacyMonsterColors;
		std::map<string, string> legacySuperUniqueColors;
		std::map<string, string> legacyMonsterLines;
		std::map<string, string> legacyMonsterHides;
		std::vector<MonsterMarks::Rule> legacyMonsterRules;

		// How monsters are marked: the marker each starts from, and the rules,
		// which the Forge's Monsters tab edits.
		MapIconStyle monsterStyles[MonsterMarks::RankCount];
		MonsterMarks::RuleList monsterRules;

		Townsfolk townsfolk;

		void ReadMonsterMarks();
		map<std::string, Toggle> Toggles;
		std::map<DWORD, std::vector<BaseSkill>> Skills;

		// How each kind of chest and container is marked, and where a sparkly
		// chest counts as a super chest.
		MapIconStyle chestStyles[ChestKind::KindCount];
		unsigned int superChestScope;

		// The kinds of shrine given a marker, as the window edits them. A shrine's
		// kind is known only from the shrine itself, so one is marked while the
		// server has sent it and not from the level's presets.
		ShrineMarks::MarkList shrineMarks;

		// The automap's own copy of how monsters, chests and shrines are marked, as
		// last saved in the Forge: taken again when the Forge's store moves on (see
		// ForgeStore::Revision), not as the Forge edits them.
		MapIconStyle drawnMonsterStyles[MonsterMarks::RankCount];
		std::vector<MonsterMarks::Rule> drawnMonsterRules;
		std::vector<unsigned int> drawnMonsterAuras;
		MapIconStyle drawnChestStyles[ChestKind::KindCount];
		unsigned int drawnSuperChestScope;
		std::vector<ShrineMarks::Mark> drawnShrineMarks;
		unsigned int drawnForgeRevision;
		void TakeForgeMarks();

		// Anchors whose chest has been seen opened this game, by level and
		// position. A preset knows nothing of whether its chest was opened, so a
		// chest opened and walked away from would otherwise be marked again.
		std::set<std::tuple<DWORD, int, int>> openedAnchors;

		// Set on joining a game, which is not on the thread the automap is
		// worked out on; the automap forgets the anchors when it next sees it.
		std::atomic<bool> forgetOpenedAnchors;

		std::vector<SuperChestAnchor> FindSuperChestAnchors(Level* level);

	public:
	Maphack();

	void ReadConfig();
	void OnLoad();
	void OnUnload();

	void LoadConfig();
	void OnSettingsChanged(const vector<string>& keys);

	void OnLoop();
	void OnDraw();
	void OnOOGDraw();
	void OnAutomapDraw();
	void OnGameJoin();
	void OnGamePacketRecv(BYTE* packet, bool *block);

	void ResetRevealed();
	void ResetPatches();
	void ApplyAutomapOriginPatch();

	void OnKey(bool up, BYTE key, LPARAM lParam, bool* block);

	// The rules, the townsfolk and the shrines' marks, for the window that edits
	// them.
	MonsterMarks::RuleList& MonsterRules() { return monsterRules; }
	ShrineMarks::MarkList& ShrineMarkList() { return shrineMarks; }
	Townsfolk& GetTownsfolk() { return townsfolk; }

	void ListMaps();
	void RevealAhead(Level* current);
	void RevealLayers(int act, const std::vector<unsigned int>& layers);
	void RevealLevel(Level* level);
	void RevealRoom(Room2* room);

	static Level* GetLevel(Act* pAct, int level);
	static AutomapLayer* InitLayer(int level);
};

void Weather_Interception();
void Lighting_Interception();
void Infravision_Interception();
void __stdcall Shake_Interception(LPDWORD lpX, LPDWORD lpY);
void HoverObject_Interception();
void DiabloMessage_Interception();

void  NPCMessageLoopPatch_ASM();
void  NPCQuestMessageStartPatch_ASM();
void  NPCQuestMessageEndPatch1_ASM();
void  NPCQuestMessageEndPatch2_ASM();

