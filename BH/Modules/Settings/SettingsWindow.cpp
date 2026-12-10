#include "SettingsWindow.h"
#include "../../About.h"
#include "../../BH.h"

using namespace Drawing;

// What the window asks for the first time it is opened. With nothing remembered
// in UI.ini it takes a share of the canvas instead, never less than this, so on
// anything past a vanilla resolution it opens larger.
#define SETTINGS_WINDOW_WIDTH	620
#define SETTINGS_WINDOW_HEIGHT	460

void SettingsWindow::OnLoad() {
	LoadConfig();

	Settings::AddKey(GetName(), Settings::Section::InterfaceConfig, "Reload Config",
		"Reload config", &reloadConfig,
		"Reads the settings and the item filter again and applies whatever changed, "
		"without restarting the game.");
	Settings::AddBool(GetName(), Settings::Section::InterfaceConfig,
		"Ctrl+R Reload Config", "Ctrl-R also reloads", &legacyReloadConfigHotkey,
		"A second binding to reload the config.", "Reload Config");

	Settings::AddBool(GetName(), Settings::Section::InterfaceWindows,
		"Fade Unfocused Windows", "Fade unfocused windows", &fadeUnfocusedWindows,
		"Draws a BH window see-through while it does not have focus, so the game "
		"shows behind it. Off, every open window stays solid.");
	Settings::AddBool(GetName(), Settings::Section::InterfaceWindows,
		"Animate Interface", "Animate interface", &animateInterface,
		"Plays animations in BH's windows and menus.");

	RegisterToggleKey(Settings::Section::InterfaceWindows, "Settings window",
		"Opens this window. Bound to nothing, it is still reached by typing "
		".settings in chat.");

	// "Settings" rather than the version string. The title bar says which window
	// this is, which matters now there is more than one of them; the version is a
	// subtitle and a footer, neither of which changes what section of UI.ini the
	// geometry is remembered under.
	CreateUI("Settings", "Settings", SETTINGS_WINDOW_WIDTH, SETTINGS_WINDOW_HEIGHT);

	GetUI()->EnableSearch("Search all settings by name");

	// The caret stays out of the box, so the arrow keys reach the settings.
	// The codex wants the opposite, which is why this is a switch and not
	// two implementations.
	SetFocusSearchOnOpen(false);

	SetEdits([](const Settings::Descriptor& setting) {
		return Settings::Layout::InSettingsWindow(setting.section);
	});

	// The one panel, whose rows are built as it draws rather than here: modules
	// register as they load and the load order is alphabetical, so at this point
	// only the modules that sort before this one have registered anything.
	SettingsPanel* panel = new SettingsPanel(GetUI());
	panel->SetOnEndSearch([this]() { SetSearchText(""); });
	AddPanel(panel);

	// The title already says BH is what this window belongs to, so the number
	// alone goes beside it - and the release alone, since the subtitle is what a
	// collapsed window shows and a commit hash is no use on a pill. Open, the
	// footer has room for the build, which is what a bug report wants.
	GetUI()->SetSubtitle(About::ReleaseNumber());
	GetUI()->SetFooterNote(About::VersionNumber());
}

void SettingsWindow::LoadConfig() {
	WindowModule::LoadConfig();
	BH::config->ReadKey("Reload Config", "VK_NUMPAD0", reloadConfig);
	BH::config->ReadBoolean("Ctrl+R Reload Config", legacyReloadConfigHotkey);
	BH::config->ReadBoolean("Fade Unfocused Windows", fadeUnfocusedWindows);
	BH::config->ReadBoolean("Animate Interface", animateInterface);
}

void SettingsWindow::OnSettingsChanged(const std::vector<std::string>& keys) {
	UI::SetFadeWithoutFocus(fadeUnfocusedWindows);
	Motion::SetOn(animateInterface);
}

std::vector<ChatCommand> SettingsWindow::GetOwnCommands() {
	std::vector<ChatCommand> commands;
	commands.push_back(ChatCommand{ "settings", { "options" }, "<search>",
		"Opens the settings window" });
	return commands;
}

// Where the settings are noticed changing, whoever changed them. On the loop
// rather than as it draws, because what modules do about it installs patches.
void SettingsWindow::OnLoop() {
	Settings::Poll();
	WindowModule::OnLoop();
}

void SettingsWindow::OnKey(bool up, BYTE key, LPARAM lParam, bool* block) {
	// Before the window's own keys, since reloading is not something the settings
	// window is doing to itself - it works whether or not the window is open.
	bool ctrl = ((GetKeyState(VK_LCONTROL) & 0x80) || (GetKeyState(VK_RCONTROL) & 0x80));
	if ((legacyReloadConfigHotkey && key == 0x52 && ctrl) ||
			(reloadConfig != 0 && key == reloadConfig)) {
		*block = true;
		if (up)
			BH::ReloadConfig();
		return;
	}

	WindowModule::OnKey(up, key, lParam, block);
}
