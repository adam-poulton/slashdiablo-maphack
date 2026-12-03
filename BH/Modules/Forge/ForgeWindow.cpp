#include "ForgeWindow.h"
#include "ForgeFile.h"
#include "ItemPanel.h"
#include "MarkerPanel.h"
#include "MonsterPanel.h"
#include "../Item/ItemDisplay.h"
#include "../Maphack/Maphack.h"
#include "../Settings/SettingsRegistry.h"
#include "../../BH.h"
#include "../../D2Ptrs.h"

// What a window nobody has sized yet opens at. The panels keep it from being
// made smaller than their contents, whatever it is asked to open at.
#define FORGE_WINDOW_WIDTH	400
#define FORGE_WINDOW_HEIGHT	300

void ForgeWindow::OnLoad() {
	LoadConfig();

	RegisterToggleKey(Settings::Category::Input, "Forge window",
		"Opens the Forge, where how chests, containers and monsters are marked on "
		"the map is styled, and the rules items are shown by are made. Bound to "
		"nothing, it is still reached by typing .forge in chat.");

	CreateTool("Forge", "Forge", FORGE_WINDOW_WIDTH, FORGE_WINDOW_HEIGHT);
	// The tabs are what the Forge styles, so they are shown even where there is
	// only one of them.
	GetUI()->SetLoneTabShown(true);

	clickables = new MarkerPanel(GetUI(), "Clickables", Settings::Category::Clickables);
	AddPanel(clickables);

	// The rules are Maphack's, which marks the monsters by them.
	Maphack* maphack = (Maphack*)BH::moduleManager->Get("maphack");
	if (maphack) {
		monsters = new MonsterPanel(GetUI(), "Monsters", Settings::Category::Monsters,
			&maphack->MonsterRules());
		AddPanel(monsters);
	}

	items = new ItemPanel(GetUI(), "Items", &ItemDisplay::ForgeFilter());
	AddPanel(items);

	// Saved as it closes and offered back while open, as the settings window is.
	// A file that cannot be saved is said across the top of every tab while the
	// window is open, and here, as the window goes, where that can no longer be
	// read.
	GetUI()->SetOnMinimized([]() -> void {
		Settings::Persist();
		for (ForgeFile* file : { BH::forge, BH::itemForge }) {
			const std::string& problem = file->GetProblem();
			if (!problem.empty() && D2CLIENT_GetPlayerUnit())
				PrintText(Red, "\377c4Forge:\377c1 %s, so your changes are not saved.",
					problem.c_str());
		}
	});
}

std::vector<ChatCommand> ForgeWindow::GetOwnCommands() {
	std::vector<ChatCommand> commands;
	commands.push_back(ChatCommand{ "forge", {}, "", "Opens the Forge" });
	return commands;
}

void ForgeWindow::OnDraw() {
	bool dirty = Settings::IsDirty();
	if (dirty != showedDirty) {
		showedDirty = dirty;
		GetUI()->SetFooterAction(dirty ? "revert changes" : "",
			[]() -> void { Settings::Revert(); });
	}

	WindowModule::OnDraw();
}
