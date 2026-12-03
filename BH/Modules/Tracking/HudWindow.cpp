#include "HudWindow.h"

// Opening the window while the HUD is placed is being done with the placing.
void HudWindow::OnLoop() {
	const bool placing = IsHudBeingPlaced();
	if (aside && (!placing || IsOpen())) {
		aside = false;
		RequestHudPlacing(false);
		ShowWindow(true);
	} else if (placing && IsOpen()) {
		aside = true;
		ShowWindow(false);
	}
	WindowModule::OnLoop();
}
