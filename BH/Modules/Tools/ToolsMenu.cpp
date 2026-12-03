#include "ToolsMenu.h"
#include "../../BH.h"
#include "../../Common.h"
#include "../Settings/SettingsRegistry.h"
#include "../Window/WindowModule.h"

using namespace Drawing;

#define TOOLS_BUTTON_KEY	"Show Tools Button"
#define TOOLS_MENU_KEY		"Tools Menu"
#define TOOLS_CONFIG_KEY	"Tools"

// The gap between the bar and the menu over it.
#define TOOLS_MENU_GAP		Tokens::Space::XXS

// The tools there are to offer: the ones the config has not switched off.
static std::vector<WindowModule*> OfferedTools() {
	std::vector<WindowModule*> offered;
	for (WindowModule* tool : WindowModule::GetTools())
		if (tool->IsOffered())
			offered.push_back(tool);
	return offered;
}

ToolsMenu::ToolsMenu() : Module("Tools"), bar(NULL), menu(NULL), showButton(true), menuKey(0),
		wantOpen(false), leftGame(false) {
}

ToolsMenu::~ToolsMenu() {
	delete menu;
	delete bar;
}

void ToolsMenu::LoadConfig() {
	BH::config->ReadBoolean(TOOLS_BUTTON_KEY, showButton);
	BH::config->ReadKey(TOOLS_MENU_KEY, "None", menuKey);
}

void ToolsMenu::OnLoad() {
	LoadConfig();

	Settings::AddBool(GetName(), Settings::Category::Display, TOOLS_BUTTON_KEY,
		"Show Tools button", &showButton,
		"Keeps a button on screen that opens the menu of BH's tools when ctrl+clicked. "
		"Off, the menu is still opened by its hotkey, under Panel hotkeys on the Input "
		"tab, and each tool by its own.");

	Settings::AddHeading(GetName(), Settings::Category::Input, Settings::Heading::PanelHotkeys);
	Settings::AddKey(GetName(), Settings::Category::Input, TOOLS_MENU_KEY, "Tools menu",
		&menuKey,
		"Opens the menu of BH's tools, as ctrl+clicking the Tools button does. The "
		"arrows move through it and Enter opens the tool they are on.");

	bar = new UI("Tools", TOOLS_CONFIG_KEY, 0, 0);
	bar->SetOnBarOpened([this]() { wantOpen = true; });
	menu = new Menuhook(InGame);

	// UI.ini from a version where each tool had a bar of its own says where the
	// Codex's was put, and the first Tools bar takes that place.
	const std::string path = BH::path + "UI.ini";
	const int unplaced = -1;
	if ((int)GetPrivateProfileInt(TOOLS_CONFIG_KEY, "minimizedX", unplaced, path.c_str()) == unplaced) {
		const int x = GetPrivateProfileInt("Codex", "minimizedX", unplaced, path.c_str());
		const int y = GetPrivateProfileInt("Codex", "minimizedY", unplaced, path.c_str());
		if (x != unplaced && y != unplaced) {
			bar->SetMinimizedX(x);
			bar->SetMinimizedY(y);
		}
	}
}

void ToolsMenu::OnLoop() {
	bar->SetVisible(showButton && !OfferedTools().empty());
}

void ToolsMenu::OnGameExit() {
	bar->SetVisible(false);
	leftGame = true;
}

void ToolsMenu::OnDraw() {
	// A menu left up as the last game ended is not brought back in this one.
	if (leftGame.exchange(false)) {
		wantOpen = false;
		menu->Close();
	}
	if (wantOpen.exchange(false))
		Open();
}

void ToolsMenu::Open() {
	const std::vector<WindowModule*> offered = OfferedTools();
	if (offered.empty())
		return;

	std::vector<MenuItem> choices;
	for (WindowModule* tool : offered) {
		MenuItem item(tool->GetTitle());
		if (tool->GetToggleKey() != 0)
			item.hotkey = GetKeyCode(tool->GetToggleKey()).literalName;
		choices.push_back(item);
	}

	const MenuPlace::Rect by(bar->GetMinimizedX(), bar->GetMinimizedY(), bar->GetBarWidth(),
		TITLE_BAR_HEIGHT);
	menu->OpenBy(by, TOOLS_MENU_GAP, MenuPlace::RoomierSide(by, Hook::GetScreenHeight()), choices,
		[offered](unsigned int picked) { offered[picked]->ShowWindow(true); });
}

void ToolsMenu::OnKey(bool up, BYTE key, LPARAM lParam, bool* block) {
	if (menuKey != 0 && key == menuKey) {
		*block = true;
		if (up && menu->IsOpen())
			menu->Close();
		else if (up)
			wantOpen = true;
		return;
	}

	// A hotkey read off the menu and pressed has done what the menu was opened
	// for. The key itself is its window's.
	if (up && menu->IsOpen()) {
		for (WindowModule* tool : OfferedTools())
			if (key == tool->GetToggleKey())
				menu->Close();
	}
}
