#pragma once

#include <Windows.h>
#include <algorithm>
#include <string>
#include <list>
#include "../Hook.h"
#include "../../MPQInit.h"
#include "../../Drawing.h"
#include "../../Config.h"

struct DisplayedStat {
	std::string name;
	int value;
	bool useValue;
};

namespace Drawing {
	class StatsDisplay;

	class StatsDisplay : public HookGroup {
		private:
			std::map<std::string, Toggle> Toggles;
			static StatsDisplay *display;
			std::string name;
			unsigned int x, y, xSize, ySize;
			unsigned int statsKey;
			unsigned int background;	// percent opaque, in quarters, 0 for none
			bool active, minimized;
			CRITICAL_SECTION crit;
			std::vector<DisplayedStat*> customStats;
		public:
			StatsDisplay(std::string name);
			~StatsDisplay();

			void LoadConfig();
			void LoadSettings();

			void Lock() { EnterCriticalSection(&crit); };
			void Unlock() { LeaveCriticalSection(&crit); };

			std::string GetName() { return name; };
			unsigned int GetX() { return x; };
			unsigned int GetY() { return y; };
			unsigned int GetXSize() { return xSize; };
			unsigned int GetYSize() { return ySize; };
			bool IsActive() { return active; };

			// Only ever drawn inside a game: what it shows is a character's.
			HookVisibility GetVisibility() { return InGame; };
			bool IsMinimized() { return minimized; };

			bool InRange(unsigned int x, unsigned int y);

			// Whether it is open and lies over a point of the screen.
			static bool At(unsigned int x, unsigned int y);

			void SetX(unsigned int newX);
			void SetY(unsigned int newY);
			void SetXSize(unsigned int newXSize);
			void SetYSize(unsigned int newYSize);
			void SetName(std::string newName) { Lock(); name = newName;  Unlock(); };
			void SetActive(bool newState) { Lock(); active = newState; Unlock(); };
			void SetMinimized(bool newState) { Lock(); minimized = newState; Unlock(); };

			void OnDraw();
			static void Draw();

			bool OnClick(bool up, unsigned int mouseX, unsigned int mouseY);
			static bool Click(bool up, unsigned int mouseX, unsigned int mouseY);

			bool OnKey(bool up, BYTE key, LPARAM lParam);
			static bool KeyClick(bool bUp, BYTE bKey, LPARAM lParam);
	};
};
