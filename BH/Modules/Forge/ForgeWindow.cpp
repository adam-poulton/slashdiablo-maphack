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
#include "../../Drawing/Organisms/Popups.h"

using namespace Drawing;

// What a window nobody has sized yet opens at: wide enough for the editors to lay
// their fields in two columns, and no taller than a rule then needs.
#define FORGE_WINDOW_WIDTH	880
#define FORGE_WINDOW_HEIGHT	480

void ForgeWindow::OnLoad() {
	LoadConfig();

	RegisterToggleKey(Settings::Section::ToolsForge, "Forge window",
		"Opens the Forge, where how chests, shrines, monsters and townsfolk are "
		"marked on the map is styled, and the rules items are shown by are made. Bound to "
		"nothing, it is still reached by typing .forge in chat.");

	CreateTool("Forge", "Forge", FORGE_WINDOW_WIDTH, FORGE_WINDOW_HEIGHT);
	GetUI()->EnableFooterSave([this]() { Save(); });
	GetUI()->EnableFooterInHand("Discard", "Confirm",
		[this]() { if (MarkerPanel* front = FrontTab()) front->DiscardInHand(); },
		[this]() { if (MarkerPanel* front = FrontTab()) front->ConfirmInHand(); });
	ask = new Dialoghook(GetUI()->GetVisibility());
	// The tabs are what the Forge styles, so they are shown even where there is
	// only one of them.
	GetUI()->SetLoneTabShown(true);

	// The shrines' marks, the rules and the townsfolk are Maphack's, which marks
	// the map by them.
	Maphack* maphack = (Maphack*)BH::moduleManager->Get("maphack");
	if (maphack)
		clickables = new ClickablesPanel(GetUI(), "Clickables", Settings::Section::ForgeClickables,
			&maphack->ShrineMarkList());
	else
		clickables = new MarkerPanel(GetUI(), "Clickables", Settings::Section::ForgeClickables);
	AddPanel(clickables);

	if (maphack) {
		monsters = new MonsterPanel(GetUI(), "Monsters", Settings::Section::ForgeMonsters,
			&maphack->MonsterRules());
		AddPanel(monsters);

		townsfolk = new TownsfolkPanel(GetUI(), "Townsfolk", Settings::Section::ForgeTownsfolk,
			&maphack->GetTownsfolk());
		AddPanel(townsfolk);
	}

	items = new ItemPanel(GetUI(), "Items", &ItemDisplay::ForgeFilter());
	AddPanel(items);
}

ForgeWindow::~ForgeWindow() {
	delete ask;
}

void ForgeWindow::AddItemRule(const ItemForge::Rule& rule) {
	ShowPanel(items);
	ShowWindow(true);
	items->AddRule(rule);
}

void ForgeWindow::AddMonsterRule(const MonsterMarks::Rule& rule) {
	if (!monsters)
		return;
	ShowPanel(monsters);
	ShowWindow(true);
	monsters->AddRule(rule);
}

MarkerPanel* ForgeWindow::FrontTab() {
	UIPanel* front = GetFrontPanel();
	for (MarkerPanel* tab : { clickables, (MarkerPanel*)monsters, (MarkerPanel*)townsfolk,
			(MarkerPanel*)items }) {
		if (tab && tab == front)
			return tab;
	}
	return NULL;
}

// Both files, whichever of them fails. One that cannot be written says so across
// the top of every tab, and what was to go into it stays unsaved.
bool ForgeWindow::Save() {
	const bool markers = BH::forge->Save(), filter = BH::itemForge->Save();
	unsaved = BH::forge->HasChanges() || BH::itemForge->HasChanges();
	if (markers && filter)
		Toasthook::Show("Forge saved");
	return markers && filter;
}

// The modules are told, since putting a value back is as much a change to act
// on as moving it was.
void ForgeWindow::Discard() {
	BH::forge->Revert();
	BH::itemForge->Revert();
	Settings::MarkAllChanged();
	unsaved = false;
}

std::string ForgeWindow::GetUpdated() {
	unsaved = BH::forge->HasChanges() || BH::itemForge->HasChanges();
	return unsaved ? "Unsaved changes" : "";
}

// Discarding cannot be undone, so it is asked about first.
void ForgeWindow::RevertUpdates() {
	discardAsked = true;
}

bool ForgeWindow::MayClose() {
	if (!unsaved)
		return true;
	closeAsked = true;
	return false;
}

void ForgeWindow::OnDraw() {
	WindowModule::OnDraw();

	const bool close = closeAsked.exchange(false), discard = discardAsked.exchange(false);
	if (!IsOpen())
		return;

	// What was just made is answered for before anything else in the footer is.
	Lock();
	MarkerPanel* front = FrontTab();
	GetUI()->SetFooterInHand(front ? front->InHand() : std::string(),
		!front || front->CanConfirmInHand());
	Unlock();

	if (close) {
		// A save that fails leaves the window open, with why across its tabs.
		ask->AskEither("Unsaved changes",
			"Save what you have changed in the Forge before closing it?",
			"Save changes", "Discard",
			[this]() {
				if (Save())
					ShowWindow(false);
			},
			[this]() {
				Discard();
				ShowWindow(false);
			});
	} else if (discard) {
		ask->Ask("Discard changes",
			"Put everything in the Forge back as it was last saved? This cannot be undone.",
			"Discard", true, [this]() { Discard(); });
	}
}

// The dialog is drawn with the screen rather than the window, so it is put away
// as the window goes, which with something unsaved is only as a game ends.
// Nothing is written: none of what the Forge changes is in BH_settings.cfg.
void ForgeWindow::OnOpenStateChanged(bool open) {
	if (!open)
		ask->Close();
}

std::vector<ChatCommand> ForgeWindow::GetOwnCommands() {
	std::vector<ChatCommand> commands;
	commands.push_back(ChatCommand{ "forge", {}, "", "Opens the Forge" });
	return commands;
}
