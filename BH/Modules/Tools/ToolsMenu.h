#pragma once
#include <atomic>
#include <vector>
#include "../Module.h"
#include "../../Drawing.h"

// The Tools button: one bar on screen that opens a menu of every window made as
// a tool (see WindowModule::CreateTool), so that the tools need one place on the
// screen between them however many there are.
class ToolsMenu : public Module {
	private:
		// The bar, which is a window that is never open.
		Drawing::UI* bar;
		Drawing::Menuhook* menu;

		bool showButton;

		// Opens the menu whether or not the button is on screen.
		unsigned int menuKey;

		// Asked for where the click or key is heard, and done as the next frame
		// is drawn, which is where text may be measured.
		std::atomic<bool> wantOpen;

		// The game was left, which is heard on a thread of BH's own.
		std::atomic<bool> leftGame;

		void Open();

	public:
		ToolsMenu();
		~ToolsMenu();

		void OnLoad();
		void LoadConfig();
		void OnLoop();
		void OnGameExit();
		void OnDraw();
		void OnKey(bool up, BYTE key, LPARAM lParam, bool* block);
};
