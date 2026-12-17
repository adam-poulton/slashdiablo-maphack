#pragma once
#include <string>
#include "HudStyle.h"
#include "../Settings/SettingsLayout.h"

// A HUD's style as something the player sets: the config keys it is kept under
// and the rows it has in the settings window, the same for every HUD. One row
// shows the style and opens the rest, which are its parts.
namespace HudStyle {
	// What a HUD writes: names with figures beside them, each in a colour, or
	// whole lines in one colour, which is its style's valueColor.
	enum Writing { NamesAndFigures, Lines };

	// What one HUD's settings are.
	struct Options {
		// What the config keys begin with: "<prefix> Text Size", "<prefix>
		// Background Opacity", "<prefix> Background Color", "<prefix> Border
		// Color", and "<prefix> Name Color" and "<prefix> Figure Color", or
		// "<prefix> Text Color" for a HUD of lines.
		const char* prefix;
		Writing writing;
		Style defaults;
		bool rainbow;	// whether a HUD of lines offers Rainbow among its colours
	};

	// Reads the style from BH's config, from a module's LoadConfig. A size and a
	// colour are kept by name, and a name that is not in the list is the default.
	void Read(const Options& options, Style& style);

	// Registers the settings, from a module's OnLoad, in the section the HUD's
	// other settings are in. `parent` is the key of the setting that turns the
	// HUD on, or "" where there is none.
	void Register(const Options& options, const std::string& owner,
		Settings::Section section, const std::string& parent, Style& style);
}
