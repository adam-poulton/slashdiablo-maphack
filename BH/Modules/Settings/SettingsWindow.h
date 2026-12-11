#pragma once
#include <string>
#include <vector>
#include "../Window/WindowModule.h"
#include "SettingsPanel.h"

// The settings window. It owns the window, its hotkey, the reload hotkey and the
// one panel, which is built from what the modules have registered, so nothing
// here knows what any particular setting is.
//
// Everything about being a window - the shared search box and footer, what
// escape does, how it is sized and remembered - belongs to WindowModule, which
// the codex shares.
class SettingsWindow : public WindowModule {
	private:
		// The reload hotkey, which used to belong to Maphack for no better reason
		// than that Maphack happened to own the settings window's visibility.
		unsigned int reloadConfig;
		bool legacyReloadConfigHotkey;

		// Every BH window's, kept here because this is the window they are all
		// set from.
		bool fadeUnfocusedWindows;

		// Whether a switch's knob and the mark under a tab slide into place.
		bool animateInterface;

	protected:
		std::vector<ChatCommand> GetOwnCommands();

	public:
		SettingsWindow() : WindowModule("Settings", "Show Settings", "VK_NUMPAD8"),
			reloadConfig(0),
			// Ctrl-R has always worked unless the config says otherwise, so that is
			// the default a missing key falls back to.
			legacyReloadConfigHotkey(true),
			fadeUnfocusedWindows(false),
			animateInterface(true) {};

		void OnLoad();
		void LoadConfig();
		void OnSettingsChanged(const std::vector<std::string>& keys);
		void OnLoop();
		void OnKey(bool up, BYTE key, LPARAM lParam, bool* block);
};
