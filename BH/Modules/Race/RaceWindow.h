#pragma once
#include "../Tracking/HudWindow.h"
#include "Race.h"

class RacePanel;

// The race window: the routes there are to time a run on, and the run being
// timed. It owns the window, its hotkey and the chat commands. Timing a run
// belongs to the Race module, which the window reads.
class RaceWindow : public HudWindow {
	private:
		RacePanel* panel = NULL;

	protected:
		std::vector<ChatCommand> GetOwnCommands();
		void OnOpenStateChanged(bool open);
		std::string GetUpdated();
		void RevertUpdates();
		bool IsHudBeingPlaced() { return Race::IsHudBeingPlaced(); }
		void RequestHudPlacing(bool placing) { Race::RequestHudPlacing(placing); }

	public:
		RaceWindow() : HudWindow("Race", "Show Race", "None") {};

		void OnLoad();
		void OnUserInput(const wchar_t* msg, bool fromGame, bool* block);
};
