#include "HudStyleSettings.h"
#include "../../BH.h"
#include "../Settings/SettingsRegistry.h"

namespace {
	const char* const kTextSize = "Text Size";
	const char* const kNameColor = "Name Color";
	const char* const kFigureColor = "Figure Color";
	const char* const kTextColor = "Text Color";
	const char* const kBackground = "Background Opacity";
	const char* const kBackgroundColor = "Background Color";
	const char* const kBorderColor = "Border Color";

	// Names the row the others are under. Nothing is kept under it.
	const char* const kAppearance = "Appearance";

	std::string KeyOf(const HudStyle::Options& options, const char* what) {
		return std::string(options.prefix) + " " + what;
	}

	const std::vector<std::string>& LineColorNames(const HudStyle::Options& options) {
		return options.rainbow ? HudStyle::RainbowColorNames() : HudStyle::ColorNames();
	}
}

namespace HudStyle {

void Read(const Options& options, Style& style) {
	style = options.defaults;

	BH::config->ReadNamed(KeyOf(options, kTextSize), style.textSize, SizeNames(),
		options.defaults.textSize);
	if (options.writing == NamesAndFigures) {
		BH::config->ReadNamed(KeyOf(options, kNameColor), style.labelColor, ColorNames(),
			options.defaults.labelColor);
		BH::config->ReadNamed(KeyOf(options, kFigureColor), style.valueColor, ColorNames(),
			options.defaults.valueColor);
	} else {
		BH::config->ReadNamed(KeyOf(options, kTextColor), style.valueColor,
			LineColorNames(options), options.defaults.valueColor);
	}
	BH::config->ReadInt(KeyOf(options, kBackground), style.background,
		options.defaults.background);
	style.background = SnapBackground(style.background);
	BH::config->ReadInt(KeyOf(options, kBackgroundColor), style.backgroundColor,
		options.defaults.backgroundColor);
	style.backgroundColor = PaletteColor(style.backgroundColor, options.defaults.backgroundColor);
	BH::config->ReadInt(KeyOf(options, kBorderColor), style.borderColor,
		options.defaults.borderColor);
	style.borderColor = PaletteColor(style.borderColor, options.defaults.borderColor);
}

void Register(const Options& options, const std::string& owner, Settings::Section section,
		const std::string& parent, Style& style) {
	const bool figures = (options.writing == NamesAndFigures);
	const std::string whole = KeyOf(options, kAppearance);
	Settings::AddHudStyle(owner, section, whole, "Appearance", &style, figures,
		"How large the text is, what it is colored, and the panel behind it.", parent);

	Settings::AddEnum(owner, section, KeyOf(options, kTextSize), "Text size",
		&style.textSize, SizeNames(), "How large the text is drawn.", whole);
	if (figures) {
		Settings::AddEnum(owner, section, KeyOf(options, kNameColor), "Name color",
			&style.labelColor, ColorNames(), "The color of what names each figure.",
			whole, OptionColors());
		Settings::AddEnum(owner, section, KeyOf(options, kFigureColor), "Figure color",
			&style.valueColor, ColorNames(), "The color of the figures.", whole,
			OptionColors());
	} else {
		Settings::AddEnum(owner, section, KeyOf(options, kTextColor), "Text color",
			&style.valueColor, LineColorNames(options), options.rainbow ?
			"The color of the text. Rainbow runs the game's colors along it." :
			"The color of the text.", whole, OptionColors());
	}
	Settings::AddSlider(owner, section, KeyOf(options, kBackground), "Background opacity",
		&style.background, 0, BackgroundMax, BackgroundStep, "%",
		"How solid the panel behind the text and its border are. At 0% there is none.", whole);
	Settings::AddColor(owner, section, KeyOf(options, kBackgroundColor), "Background color",
		&style.backgroundColor, "The color of the panel behind the text.", whole);
	Settings::AddColor(owner, section, KeyOf(options, kBorderColor), "Border color",
		&style.borderColor, "The color of the line round the panel behind the text.", whole);
}

}
