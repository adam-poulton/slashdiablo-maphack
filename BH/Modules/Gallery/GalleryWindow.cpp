#ifdef BH_AGENT

#include "GalleryWindow.h"
#include "../../BH.h"
#include "GalleryPanels.h"

// What a window nobody has sized yet opens at: the controls' grid, whole.
#define GALLERY_WINDOW_WIDTH	660
#define GALLERY_WINDOW_HEIGHT	400

void GalleryWindow::OnLoad() {
	// Away until it is asked for, where every other window starts as a bar on
	// screen: a scenario that is not about the gallery finds BH as a player has it.
	BH::config->ReadToggle("Show Gallery", "None", false, Toggles["Show Gallery"]);

	CreateUI("Gallery", "Gallery", GALLERY_WINDOW_WIDTH, GALLERY_WINDOW_HEIGHT);

	AddPanel(new GalleryControlsPanel(GetUI()));
	AddPanel(new GalleryListsPanel(GetUI()));
	AddPanel(new GalleryTokensPanel(GetUI()));
	AddPanel(new GalleryLayoutPanel(GetUI()));
	AddPanel(new GalleryMorePanel(GetUI()));
}

std::vector<ChatCommand> GalleryWindow::GetOwnCommands() {
	return {
		{ "gallery", {}, "", "Opens the gallery of BH's controls" },
	};
}

#endif
