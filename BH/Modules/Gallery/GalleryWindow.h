#pragma once
#ifdef BH_AGENT

#include "../Window/WindowModule.h"

// The gallery: every control BH's windows are built from, in each state it can
// be put in, on one window. Built only into the agent build (BHAgent=true),
// where a scenario photographs it to see the whole of the design system at once
// rather than hunting each control down in the window that happens to use it.
class GalleryWindow : public WindowModule {
	protected:
		std::vector<ChatCommand> GetOwnCommands();

	public:
		GalleryWindow() : WindowModule("Gallery", "Show Gallery", "None") {};

		void OnLoad();
};

#endif
