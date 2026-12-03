#include "HudWindow.h"

// Opening the window while the HUD is placed is being done with the placing.
void HudWindow::OnLoop() {
	const bool placing = IsHudBeingPlaced();
	const bool back = aside && (!placing || IsOpen());
	if (back) {
		RequestHudPlacing(false);
		ShowWindow(true);
	} else if (placing && IsOpen()) {
		aside = true;
		ShowWindow(false);
	}
	WindowModule::OnLoop();
	if (back)
		aside = false;
}
