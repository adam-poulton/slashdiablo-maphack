#pragma once
#include "../Window/WindowModule.h"

// A window whose module has a HUD to place. The window stands where the HUD may
// be or be wanted, so it is put away while the HUD is placed, however that was
// asked for, and comes back on the tab it was on.
class HudWindow : public WindowModule {
	private:
		bool aside;

	protected:
		// Out of the way of the HUD, to come back after, rather than closed.
		bool IsAside() const override { return aside; }

		virtual bool IsHudBeingPlaced() = 0;
		virtual void RequestHudPlacing(bool placing) = 0;

	public:
		HudWindow(const char* name, const char* keyName, const char* defaultKey) :
			WindowModule(name, keyName, defaultKey), aside(false) {};

		void OnLoop();
};
