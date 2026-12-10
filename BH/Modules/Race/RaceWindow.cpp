#include "RaceWindow.h"
#include "../../Common.h"
#include "../../D2Helpers.h"
#include "../../StringUtil.h"
#include "../Settings/SettingsRegistry.h"
#include "RaceHudLayout.h"
#include "RacePanel.h"

// What a window nobody has sized yet opens at.
#define RACE_WINDOW_WIDTH	668
#define RACE_WINDOW_HEIGHT	400

void RaceWindow::OnLoad() {
	LoadConfig();

	RegisterToggleKey(Settings::Section::RaceKeys, "Race window",
		"Opens the race window: the routes there are to time a run on, and the "
		"run being timed. "
		"Bound to nothing, it is still reached by typing .race in chat.");

	CreateTool("Race", "Race", RACE_WINDOW_WIDTH, RACE_WINDOW_HEIGHT);
	panel = new RacePanel(GetUI());
	AddPanel(panel);
	GetUI()->EnableFooterInHand("Discard", "Confirm", [this]() { panel->DiscardInHand(); },
		[this]() { panel->ConfirmInHand(); });
}

// A route being changed is what the footer is about, until it is confirmed or
// discarded there.
void RaceWindow::OnDraw() {
	HudWindow::OnDraw();
	if (!IsOpen())
		return;
	Lock();
	GetUI()->SetFooterInHand(panel->InHand(), true, panel->CanDiscardInHand());
	Unlock();
}

std::vector<ChatCommand> RaceWindow::GetOwnCommands() {
	return {
		{ "race", {}, "<hud view|hud move>", "Opens the race window" },
		{ "run", {}, "<start|stop|split|undo|skip>", "Times a run" },
		{ "route", {}, "<name>", "Picks the route runs are timed on" },
	};
}

// The route picked here is a setting, written as the window goes.
void RaceWindow::OnOpenStateChanged(bool open) {
	if (!open)
		Settings::Persist();
}

void RaceWindow::OnUserInput(const wchar_t* msg, bool fromGame, bool* block) {
	const std::string asked = ToLower(ReadCommandArgument(msg));

	if (GetInvokedCommand() == "run") {
		*block = true;
		const std::pair<const char*, Race::RunAction> actions[] = {
			{ "start", Race::RunStart }, { "stop", Race::RunStop },
			{ "reset", Race::RunStop }, { "split", Race::RunSplit },
			{ "undo", Race::RunUndo }, { "skip", Race::RunSkip },
		};
		for (const auto& action : actions) {
			if (asked == action.first) {
				Race::RequestRun(action.second);
				return;
			}
		}
		Print("\377c4Race:\377c0 .run takes start, stop, split, undo or skip.");
		return;
	}

	if (GetInvokedCommand() == "route") {
		*block = true;
		if (!asked.empty()) {
			Race::RequestRoute(asked);
			return;
		}
		Print("\377c4Race:\377c0 .route takes one of:");
		for (const std::string& name : Race::RouteNames())
			Print("  %s", name.c_str());
		return;
	}

	// ".race hud" and what to do with it.
	const std::string hud = "hud";
	if (asked.compare(0, hud.size(), hud) == 0) {
		*block = true;
		if (!Race::IsEnabled()) {
			Print("\377c4Race:\377c0 the race timer is off.");
			return;
		}
		const std::string what = Trim(asked.substr(hud.size()));
		if (what == "move") {
			Race::RequestHudPlacing(true);
			return;
		}
		const RaceHudLayout::View view = RaceHudLayout::ViewNamed(what);
		if (view == RaceHudLayout::ViewCount) {
			std::string views;
			for (int each = 0; each < RaceHudLayout::ViewCount; each++)
				views += std::string(each ? ", " : "") +
					ToLower(RaceHudLayout::NameOf((RaceHudLayout::View)each));
			Print("\377c4Race:\377c0 .race hud takes a view (%s) or move.", views.c_str());
			return;
		}
		Race::RequestHudView(view);
		return;
	}

	WindowModule::OnUserInput(msg, fromGame, block);
}
