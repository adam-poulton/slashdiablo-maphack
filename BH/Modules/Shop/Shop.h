#pragma once
#include <atomic>
#include <set>
#include <string>
#include <vector>
#include "../Module.h"
#include "../../Config.h"
#include "GambleMarks.h"
#include "GambleRefresh.h"

struct UnitAny;

// What an NPC's trade window is made to say: the shop's items the item filter
// would mark on the map, the gamble window's items of a base the player has
// marked, and how soon the game lets the next buy or sell through. A gamble
// window can also be rerolled, from a key or a button of its own.
class Shop : public Module {
public:
	Shop() : Module("Shop"), npcId(0), npcKind(0), contentsKey(0),
		contentsChangedAt(0), announced(false), familiesBuilt(false),
		pendingMark(false), pendingClear(false), refreshNpcId(0), refreshTab(0),
		automapHidden(false), automapWasOn(0), panelsOpen(0), panelsClosed(0),
		keepingPanels(false), pendingRefresh(false), buttonHeld(false), refreshBusy(false),
		windowDown(false), awaitingTalk(0), talkAnswered(false) {};

	void OnLoad();
	void OnUnload();
	void LoadConfig();
	void OnSettingsChanged(const vector<string>& keys);

	void OnLoop();
	void OnDraw();
	void OnGameExit();
	void OnKey(bool up, BYTE key, LPARAM lParam, bool* block);
	void OnLeftClick(bool up, unsigned int x, unsigned int y, bool* block);
	void OnRightClick(bool up, unsigned int x, unsigned int y, bool* block);
	void OnGamePacketRecv(BYTE* packet, bool* block);

	// How to draw an item's backdrop: the palette colour, and the rectangle's mode
	// or -1 to keep the game's. False to leave the backdrop as the game drew it.
	// Asked once per grid cell per frame, so it only looks up.
	static bool BackdropFor(UnitAny* item, BYTE& color, int& mode);

private:
	// Settings.
	bool shortenBuyCooldown;
	Toggle highlights;
	unsigned int highlightSource;
	unsigned int highlightColor;
	unsigned int highlightOpacity;
	bool markTabs;
	bool announceMatches;
	unsigned int markKey;
	unsigned int clearMarksKey;
	unsigned int markColor;
	unsigned int markOpacity;
	bool markTiers;
	bool rememberMarks;
	std::string marksText;
	Toggle refresh;
	bool refreshButton;
	bool keepTab;

	// The window open now, and what was last worked out about it.
	DWORD npcId;
	BYTE npcKind;
	unsigned int contentsKey;
	DWORD contentsChangedAt;
	bool announced;
	int tabColor[4];		// the first match's colour on each tab, -1 for none
	std::vector<std::string> matchNames;

	std::vector<std::string> marks;
	std::set<std::string> markedCodes;
	GambleMarks::TierFamilies families;
	bool familiesBuilt;

	// The gamble window being refreshed: its NPC, and the tab it had selected.
	GambleRefresh::Machine refresher;
	DWORD refreshNpcId;
	BYTE refreshTab;
	bool automapHidden;
	DWORD automapWasOn;
	// The side panels open before a refresh took the window down, and as taking
	// it down left them; the first is kept while it is down.
	DWORD panelsOpen;
	DWORD panelsClosed;
	bool keepingPanels;

	// Set from the input thread, carried out on the game loop.
	std::atomic<bool> pendingMark;
	std::atomic<bool> pendingClear;
	std::atomic<bool> pendingRefresh;
	// The refresh button is down: pressed on it, not yet let go.
	std::atomic<bool> buttonHeld;
	// A refresh is under way, and it has the window down while the new one
	// comes.
	std::atomic<bool> refreshBusy;
	std::atomic<bool> windowDown;
	// The NPC whose answer to a refresh's talk is still to come, and whether it
	// has come: set on the game loop, answered from the packet handler.
	std::atomic<DWORD> awaitingTalk;
	std::atomic<bool> talkAnswered;

	void ApplyPatches();
	void StartRefresh();
	void TickRefresh();
	void RefreshFinished(GambleRefresh::Outcome outcome);
	void TakeWindowDown();
	void DrawWindowInPlace();
	void HideAutomap();
	void ShowAutomapAgain();
	bool RefreshButtonShown();
	void DrawRefreshButton();
	void ApplyPendingKeys();
	void MarkHovered();
	void MarksChanged(bool writeText);
	void BuildFamilies();

	void EndUnansweredTrade();
	void FollowWindow();
	void Forget();
	unsigned int ContentsKey(UnitAny* npc);
	void Rebuild(UnitAny* npc);
	void Announce(UnitAny* npc);
	void DrawTabMarkers();
};
