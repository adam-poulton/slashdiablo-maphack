#pragma once
#include <map>
#include <string>
#include <vector>
#include "../Module.h"
#include "../../Config.h"
#include "../../Drawing.h"
#include "../Settings/SettingsRegistry.h"
#include "UIPanel.h"

// A module that owns one window: its hotkey, its panels, the chrome they share,
// and the input that belongs to the window rather than to any panel.
//
// The codex and the settings window are both windows in this sense, so this is
// a base class rather than part of either. A window feature added here reaches
// both; one added to a window reaches only that window, and the two drift apart.
class WindowModule : public Module {
	private:
		CRITICAL_SECTION crit;
		Drawing::UI* ui;
		std::vector<UIPanel*> panels;

		std::string toggleName;
		std::string toggleDefaultKey;

		bool wasOpen;			// so opening and closing can be noticed
		std::string lastSearch;	// last text seen in the shared search box
		UIPanel* lastFront;		// panel the chrome was last brought up to date for

		bool searchEveryPanel;	// every panel filters, not just the one in front
		bool focusSearchOnOpen;

		// Whether the search box has been told to say when Enter is pressed in
		// it, and whether it has been since the window last drew.
		bool searchHooked = false, searchSubmitted = false;

		// Whether the press of Escape now down was a text box's, which the
		// release then leaves the window open after.
		bool escapeWasBoxes = false;

		bool editsSettings = false;	// whether the window changes settings
		Settings::Scope edits;		// and which

		void CyclePanel(int delta);

		// Brings the search box and the footer up to date, and hands the panels
		// whatever is in the box. Assumes the lock is held.
		void UpdateChrome();

		// Hands a search to whichever panels are listening. Assumes the lock is
		// held.
		void DeliverSearch(const std::string& text);

		// Keeps the window at least as large as it and its panels say they need.
		// 0 from all of them leaves the window's own minimum. Assumes the lock is
		// held.
		void ApplyMinSize();

	protected:
		std::map<std::string, Toggle> Toggles;

		// Tells the panels the window has appeared or gone away. Driven by
		// OnLoop() for a window inside a game; a window drawn out of one has no
		// loop to be driven by and calls this itself.
		void CheckOpenState();

		// The same news, for whatever the window owns rather than a panel does.
		// A panel cannot be told to put back what it does not own: the search
		// box is emptied here for that reason, and anything else the window
		// shares between its panels belongs here with it.
		virtual void OnOpenStateChanged(bool open) {};

		// Says which settings the window changes. Its footer then says when any of
		// them has been, and offers them back as they were when the window opened.
		// They are written to their files as the window closes.
		void SetEdits(Settings::Scope scope);

		// What the footer says has been changed since the window opened, or "" for
		// nothing, and putting it back. For a window that changes something other
		// than settings, or only on some of its panels.
		virtual std::string GetUpdated();
		virtual void RevertUpdates();

		// Whether the window is away only for a moment, to come back as it was.
		virtual bool IsAside() const { return false; };

		// Asked as the player puts the window away: with its button, a right click
		// on its bar, Escape or its key. A window with something to ask first
		// answers false, which keeps it open, asks as it next draws, and puts
		// itself away with ShowWindow() once it has been answered. Asked where the
		// input is heard, so it reads nothing but what it is safe to read there.
		virtual bool MayClose() { return true; };

		// The least width the window itself needs, whatever its panels do. Asked
		// as the window is drawn, so it can measure text.
		virtual unsigned int GetMinWidth() { return 0; };

		// Builds the window. Called from the subclass's OnLoad before any panel
		// is added, since a panel measures itself against the window. Made
		// without a bar, the window is drawn only while it is open.
		void CreateUI(std::string title, std::string configKey,
			unsigned int xSize, unsigned int ySize, bool hasBar = true);

		// Builds the window as one of the tools: it has no bar of its own, and is
		// opened from the Tools menu, which lists it by its title.
		void CreateTool(std::string title, std::string configKey,
			unsigned int xSize, unsigned int ySize);
		void AddPanel(UIPanel* panel);

		Drawing::UI* GetUI() { return ui; };
		const std::vector<UIPanel*>& GetPanels() { return panels; };

		// Whether the search box filters every panel or only the one in front,
		// and whether it takes the caret when the window opens. A window opened
		// to be read wants the caret in the box; one opened to be browsed with
		// the arrow keys does not.
		void SetSearchEveryPanel(bool every) { searchEveryPanel = every; };
		void SetFocusSearchOnOpen(bool focus) { focusSearchOnOpen = focus; };

		// Offers the key that summons the window as a setting, in the section
		// the rest of what the window is for is set in. Called from the subclass's
		// OnLoad, and only by a window there is a point in binding: one that
		// appears by itself has no key to offer.
		//
		// The hotkey alone and not the toggle it belongs to, whose state is
		// whether the window is on screen this moment.
		void RegisterToggleKey(Settings::Section section, std::string label,
			std::string help);

		// The commands the window answers itself, as opposed to those its panels
		// answer. Merged with the panels' by GetCommands().
		virtual std::vector<ChatCommand> GetOwnCommands() {
			return std::vector<ChatCommand>();
		};

		// Whatever was typed after the command. A command with no argument leaves
		// the pointer just past the end of it, so this reads defensively and keeps
		// only printable characters.
		static std::string ReadCommandArgument(const wchar_t* msg);

	public:
		WindowModule(std::string moduleName, std::string toggleName,
			std::string toggleDefaultKey);
		virtual ~WindowModule();

		void Lock() { EnterCriticalSection(&crit); };
		void Unlock() { LeaveCriticalSection(&crit); };

		// The panel in front, and only while the window is on screen.
		UIPanel* GetActivePanel();

		// The panel in front, whether or not the window is on screen.
		UIPanel* GetFrontPanel();

		UIPanel* GetPanelForCommand(const std::string& command);

		bool IsOpen();

		// Every window made as a tool, in the order of their titles.
		static const std::vector<WindowModule*>& GetTools();

		// Opens the tool of a title, in front, on the panel of a name where one
		// is given. Nothing where the config has switched that tool off, as the
		// Tools menu leaves it out.
		static void OpenTool(const std::string& title, const std::string& panel = "");

		std::string GetTitle() { return ui ? ui->GetName() : std::string(); };

		// Whether the window is switched on, which its line in the config says.
		bool IsOffered() { return Toggles[toggleName].state; };

		// The key that summons the window, 0 where there is none.
		unsigned int GetToggleKey() { return Toggles[toggleName].toggle; };

		// Collapses to the title bar, or to nothing for a window without one.
		void ShowWindow(bool show);
		void ShowPanel(UIPanel* panel);

		// Puts text in the shared search box and hands it straight to the panels,
		// for a search that arrived from outside the window.
		void SetSearchText(const std::string& text);

		void LoadConfig();
		void MpqLoaded();
		std::vector<ChatCommand> GetCommands();

		void OnLoop();
		void OnGameExit();
		void OnDraw();
		void OnKey(bool up, BYTE key, LPARAM lParam, bool* block);

		// Opens the window on whichever panel answers the command that was typed,
		// with whatever followed it put in the search box. Every window that
		// answers a command wants this, so it is here rather than written out once
		// per window.
		void OnUserInput(const wchar_t* msg, bool fromGame, bool* block);
};
