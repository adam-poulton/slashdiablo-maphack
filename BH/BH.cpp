#define _DEFINE_PTRS
#include "BH.h"
#include "DataFiles.h"
#include <Shlwapi.h>
#include <psapi.h>
#include "D2Ptrs.h"
#include "D2Intercepts.h"
#include "D2Handlers.h"
#include "Modules.h"
#include "MPQReader.h"
#include "MPQInit.h"
#include "StatDescriptions.h"
#include "TableReader.h"
#include "Catalogue/Catalogues.h"
#include "Task.h"
#include "FilterSource.h"
#include "Modules/Settings/SettingsRegistry.h"
#include "Modules/Forge/ForgeFile.h"

string BH::path;
HINSTANCE BH::instance;
ModuleManager* BH::moduleManager;
Config* BH::config;
Config* BH::itemConfig;
ForgeFile* BH::forge;
ForgeFile* BH::itemForge;
string BH::itemFilterSource = FilterSource::Default;
Drawing::StatsDisplay* BH::statsDisplay;
bool BH::initialized;
bool BH::cGuardLoaded;
WNDPROC BH::OldWNDPROC;
map<string, Toggle>* BH::MiscToggles;
map<string, Toggle>* BH::MiscToggles2;
map<size_t, string> BH::drops;

Patch* patches[] = {
	new Patch(Call, D2CLIENT, { 0x44230, 0x45280 }, (int)GameLoop_Interception, 7),

	new Patch(Jump, D2CLIENT, { 0xC3DB4, 0x1D7B4 }, (int)GameDraw_Interception, 6),
	new Patch(Jump, D2CLIENT, { 0x626C9, 0x73469 }, (int)GameAutomapDraw_Interception, 5),
	new Patch(Call, D2CLIENT, { 0x44E2A, 0 }, (int)SelectUnitUnderCursor, 5),
	new Patch(Call, D2CLIENT, { 0x4437B, 0 }, (int)DrawGameUI, 5),

	new Patch(Call, BNCLIENT, { 0xEAB6, 0xCEB6 }, (int)ChatPacketRecv_Interception, 0xEABE - 0xEAB6),
	new Patch(Call, D2MCPCLIENT, { 0x69D7, 0x6297 }, (int)RealmPacketRecv_Interception, 5),
	new Patch(Call, D2CLIENT, { 0xACE61, 0x83301 }, (int)GamePacketRecv_Interception, 5),
	new Patch(Call, D2CLIENT, { 0x70B75, 0xB24FF }, (int)GameInput_Interception, 5),
	new Patch(Call, D2MULTI, { 0xD753, 0x11D63 }, (int)ChannelInput_Interception, 5),
	new Patch(Call, D2MULTI, { 0x10781, 0x14A9A }, (int)ChannelWhisper_Interception, 5),
	new Patch(Jump, D2MULTI, { 0x108A0, 0x14BE0 }, (int)ChannelChat_Interception, 6),
	new Patch(Jump, D2MULTI, { 0x107A0, 0x14850 }, (int)ChannelEmote_Interception, 6),

	// 1.13c only. When an item's oskill or "+N to a skill" stat falls to nothing
	// for a skill, the client asks GetSkillLevel whether to keep the skill, and
	// keeps it only for points in it, dropping one another item still gives
	// (Enigma's Teleport, once an orb with +1 to Teleport comes off) while the
	// server keeps it; the skill's hotkeys then do nothing.
	new Patch(Call, D2CLIENT, { 0x18CA0, 0 }, (int)ItemSkillDropped_Interception, 5),

	// 1.13c only. Once a read ahead of a monster's or object's image has been
	// unpacked, which is on Storm's thread, the game makes room for it in D2CMP's
	// image cache by evicting blocks there and then. In a full cache that can be
	// the block the main thread is filling, and the game crashes on the image
	// that is left with no pixels (D2CMP 0xDF8D).
	new Patch(Call, D2CMP, { 0xD7C5, 0 }, (int)ImageUnpacked_Interception, 5),
};

Patch* BH::oogDraw = new Patch(Call, D2WIN, { 0x18911, 0xEC61 }, (int)OOGDraw_Interception, 5);

unsigned int index = 0;
bool BH::Startup(HINSTANCE instance, VOID* reserved) {

	BH::instance = instance;
	if (reserved != NULL) {
		cGuardModule* pModule = (cGuardModule*)reserved;
		if (!pModule)
			return FALSE;
		path.assign(pModule->szPath);
		cGuardLoaded = true;
	}
	else {
		char szPath[MAX_PATH];
		GetModuleFileName(BH::instance, szPath, MAX_PATH);
		PathRemoveFileSpec(szPath);
		path.assign(szPath);
		path += "\\";
		cGuardLoaded = false;
	}


	initialized = false;
	Initialize();
	return true;
}

void BH::Initialize()
{
	moduleManager = new ModuleManager();
	config = new Config(DataFiles::Settings);
	if(!config->Parse()) {
		config->SetConfigName(DataFiles::DefaultSettings);
		if(!config->Parse()) {
			string msg = "Could not find BH settings.\nAttempted to load " +
				path + DataFiles::Settings + " (failed).\nAttempted to load "+
				path + DataFiles::DefaultSettings + " (failed).\n\nDefaults loaded.";
			MessageBox(NULL, msg.c_str(), "Failed to load BH config", MB_OK);
		}
	}
	itemConfig = new Config("");
	ReadItemConfig();

	// Read before any module loads: the modules bind what the Forge styles to it
	// as they read their config.
	forge = new ForgeFile(path + DataFiles::ForgeMarkers);
	forge->Load();
	itemForge = new ForgeFile(path + DataFiles::ForgeItems);
	itemForge->Load();

	// Do this asynchronously because D2GFX_GetHwnd() will be null if
	// we inject on process start
	Task::Enqueue([]() -> void {
		std::chrono::milliseconds duration(200);
		while(!D2GFX_GetHwnd()) {
			std::this_thread::sleep_for(duration);
		}
		BH::OldWNDPROC = (WNDPROC)GetWindowLong(D2GFX_GetHwnd(), GWL_WNDPROC);
		SetWindowLong(D2GFX_GetHwnd(), GWL_WNDPROC, (LONG)GameWindowEvent);
	});

	Task::InitializeThreadPool(2);

	// Read the MPQ Data asynchronously
	//CreateThread(0, 0, LoadMPQData, 0, 0, 0);
	Task::Enqueue([]() -> void {
		ReadMPQFiles();
		InitializeMPQData();
		Tables::initTables();
		// Read the catalogues here, ahead of the modules and off the drawing
		// thread: the stat index has to hold what every source grants, which
		// is not work a frame can absorb.
		StatDescriptions::Initialize();
		Catalogue::Load();
		moduleManager->MpqLoaded();
	});

	
	new ScreenInfo();
	new Gamefilter();
	new Bnet();
	new Item();
	new AutoTele();
	new Party();
	new ItemMover();
	new Maphack();
	new ChatColor();
	new ChatLink();
	new Shop();
	new NpcTalk();
	new GameLoad();
	new TownPortal();
	new MovementMode();
	new CubePickup();
	new QuickCast();
	new Session();
	new SessionWindow();
	new Race();
	new RaceWindow();
	new StashExport();
	new AccountsWindow();
	new CodexWindow();
	new ForgeWindow();
	new SettingsWindow();
	new ToolsMenu();
#ifdef BH_AGENT
	new AgentDriver();
	new GalleryWindow();
	new AccountsPreviewWindow();
#endif

	moduleManager->LoadModules();

	statsDisplay = new Drawing::StatsDisplay("Stats");

	MiscToggles = ((AutoTele*)moduleManager->Get("autotele"))->GetToggles();
	MiscToggles2 = ((Item*)moduleManager->Get("item"))->GetToggles();

	// Injection would occasionally deadlock (I only ever saw it when using Tabbed Diablo
	// but theoretically it could happen during regular injection):
	// Worker thread in DllMain->LoadModules->AutoTele::OnLoad->UITab->SetCurrentTab->Lock()
	// Main thread in GameDraw->UI::OnDraw->D2WIN_SetTextSize->GetDllOffset->GetModuleHandle()
	// GetModuleHandle can invoke the loader lock which causes the deadlock, so delay patch
	// installation until after all startup initialization is done.
	for (int n = 0; n < (sizeof(patches) / sizeof(Patch*)); n++) {
		patches[n]->Install();
	}

	// Apart from the others: it is never removed, so it is not one of them.
	InstallNetContextGuard();

	if (!D2CLIENT_GetPlayerUnit())
		oogDraw->Install();

	// GameThread can potentially run oogDraw->Install, so create the thread after all
	// loading/installation finishes.
	CreateThread(0, 0, GameThread, 0, 0, 0);

	initialized = true;
}

bool BH::Shutdown() {
	if (initialized){
		moduleManager->UnloadModules();

		delete moduleManager;
		delete statsDisplay;

		SetWindowLong(D2GFX_GetHwnd(), GWL_WNDPROC, (LONG)BH::OldWNDPROC);
		for (int n = 0; n < (sizeof(patches) / sizeof(Patch*)); n++) {
			delete patches[n];
		}

		oogDraw->Remove();
		delete config;
		delete itemConfig;
	}
	
	return true;
}

// The filter named in the settings, which a reload re-reads: a filter chosen by
// editing the file is picked up the same way one chosen in the settings window is.
void BH::ReadItemConfig() {
	config->ReadString("Item Filter", itemFilterSource);
	FilterSource::Load(itemConfig, itemFilterSource);
}

void BH::SelectItemFilter(const string& name) {
	itemFilterSource = name;
	FilterSource::Load(itemConfig, itemFilterSource);
}

bool BH::ReloadConfig() {
	if (initialized){
		config->Parse();
		ReadItemConfig();
		forge->Load();
		itemForge->Load();
		if (D2CLIENT_GetPlayerUnit()) {
			PrintText(0, "Reloading config: %s", config->GetConfigName().c_str());
			PrintText(0, "Reloading Item config: %s", itemConfig->GetConfigName().c_str());
		}
		moduleManager->ReloadConfig();
		statsDisplay->LoadConfig();
		statsDisplay->LoadSettings();
		// What was just read is what there is to go back to; but every module has
		// to be told, since a reload changes values under them exactly as the
		// settings window does, and the window has to redraw what it shows.
		Settings::Remember();
		Settings::MarkAllChanged();
	}
	return true;
}
