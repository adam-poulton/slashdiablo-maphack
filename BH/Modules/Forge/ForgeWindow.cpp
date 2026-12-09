#include "ForgeWindow.h"
#include "ClickablesPanel.h"
#include "ForgeFile.h"
#include "ItemPanel.h"
#include "MarkerPanel.h"
#include "MonsterPanel.h"
#include "TownsfolkPanel.h"
#include "../Item/ItemDisplay.h"
#include "../Maphack/Maphack.h"
#include "../Settings/SettingsRegistry.h"
#include "../../BH.h"
#include "../../D2Ptrs.h"

// What a window nobody has sized yet opens at: wide enough for the editors to lay
// their fields in two columns, and no taller than a rule then needs.
#define FORGE_WINDOW_WIDTH	880
#define FORGE_WINDOW_HEIGHT	480

void ForgeWindow::OnLoad() {
	LoadConfig();

	RegisterToggleKey(Settings::Category::Input, "Forge window",
		"Opens the Forge, where how chests, shrines, monsters and townsfolk are "
		"marked on the map is styled, and the rules items are shown by are made. Bound to "
		"nothing, it is still reached by typing .forge in chat.");

	CreateTool("Forge", "Forge", FORGE_WINDOW_WIDTH, FORGE_WINDOW_HEIGHT);
	// The tabs are what the Forge styles, so they are shown even where there is
	// only one of them.
	GetUI()->SetLoneTabShown(true);

	// The shrines' marks, the rules and the townsfolk are Maphack's, which marks
	// the map by them.
	Maphack* maphack = (Maphack*)BH::moduleManager->Get("maphack");
	if (maphack)
		clickables = new ClickablesPanel(GetUI(), "Clickables", Settings::Category::Clickables,
			&maphack->ShrineMarkList());
	else
		clickables = new MarkerPanel(GetUI(), "Clickables", Settings::Category::Clickables);
	AddPanel(clickables);

	if (maphack) {
		monsters = new MonsterPanel(GetUI(), "Monsters", Settings::Category::Monsters,
			&maphack->MonsterRules());
		AddPanel(monsters);

		townsfolk = new TownsfolkPanel(GetUI(), "Townsfolk", Settings::Category::Townsfolk,
			&maphack->GetTownsfolk());
		AddPanel(townsfolk);
	}

	items = new ItemPanel(GetUI(), "Items", &ItemDisplay::ForgeFilter());
	AddPanel(items);

	SetEdits([](const Settings::Descriptor& setting) {
		return setting.category == Settings::Category::Clickables ||
			setting.category == Settings::Category::Monsters ||
			setting.category == Settings::Category::Townsfolk ||
			setting.category == Settings::Category::Items;
	});
}

void ForgeWindow::AddItemRule(const ItemForge::Rule& rule) {
	ShowPanel(items);
	ShowWindow(true);
	// What Revert changes goes back to is remembered as the window is seen to
	// have opened, which has to be before the rule is in.
	CheckOpenState();
	items->AddRule(rule);
}

void ForgeWindow::AddMonsterRule(const MonsterMarks::Rule& rule) {
	if (!monsters)
		return;
	ShowPanel(monsters);
	ShowWindow(true);
	CheckOpenState();
	monsters->AddRule(rule);
}

// A file that cannot be saved is said across the top of every tab while the
// window is open, and here, as the window goes, where that can no longer be read.
void ForgeWindow::OnOpenStateChanged(bool open) {
	if (open || !D2CLIENT_GetPlayerUnit())
		return;
	for (ForgeFile* file : { BH::forge, BH::itemForge }) {
		const std::string& problem = file->GetProblem();
		if (!problem.empty())
			PrintText(Red, "\377c4Forge:\377c1 %s, so your changes are not saved.",
				problem.c_str());
	}
}

std::vector<ChatCommand> ForgeWindow::GetOwnCommands() {
	std::vector<ChatCommand> commands;
	commands.push_back(ChatCommand{ "forge", {}, "", "Opens the Forge" });
	return commands;
}
