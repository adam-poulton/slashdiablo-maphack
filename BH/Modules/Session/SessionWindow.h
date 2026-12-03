#pragma once
#include "../Window/WindowModule.h"

// The session window: the session being played and those before it, and the one
// picked looked through. It owns the window, its hotkey and the chat commands.
// What a session is and what it has come to belong to the Session module, which
// the window reads.
class SessionWindow : public WindowModule {
	private:
		bool aside;		// out of the way of a HUD being placed, to come back after

	protected:
		std::vector<ChatCommand> GetOwnCommands();
		void OnOpenStateChanged(bool open);

	public:
		SessionWindow() : WindowModule("Session", "Show Session", "None"), aside(false) {};

		void OnLoad();
		void OnLoop();
		void OnUserInput(const wchar_t* msg, bool fromGame, bool* block);
};
