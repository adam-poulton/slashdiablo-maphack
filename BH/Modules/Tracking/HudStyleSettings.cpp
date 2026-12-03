#include "HudStyleSettings.h"
#include "../../BH.h"
#include "../Settings/SettingsRegistry.h"

namespace {
	const char* const kTextSize = "Text Size";
	const char* const kNameColor = "Name Color";
	const char* const kFigureColor = "Figure Color";
	const char* const kTextColor = "Text Color";
	const char* const kBackground = "Background Opacity";

	std::string KeyOf(const HudStyle::Options& options, const char* what) {
		return std::string(options.prefix) + " " + what;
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
		BH::config->ReadNamed(KeyOf(options, kTextColor), style.valueColor, ColorNames(),
			options.defaults.valueColor);
	}
	BH::config->ReadInt(KeyOf(options, kBackground), style.background,
		options.defaults.background);
	style.background = SnapBackground(style.background);
}

void Register(const Options& options, const std::string& owner, const std::string& category,
		const std::string& parent, Style& style) {
	Settings::AddEnum(owner, category, KeyOf(options, kTextSize), "Text size",
		&style.textSize, SizeNames(), "How large the text is drawn.", parent);
	if (options.writing == NamesAndFigures) {
		Settings::AddEnum(owner, category, KeyOf(options, kNameColor), "Name color",
			&style.labelColor, ColorNames(), "The color of what names each figure.",
			parent, OptionColors());
		Settings::AddEnum(owner, category, KeyOf(options, kFigureColor), "Figure color",
			&style.valueColor, ColorNames(), "The color of the figures.", parent,
			OptionColors());
	} else {
		Settings::AddEnum(owner, category, KeyOf(options, kTextColor), "Text color",
			&style.valueColor, ColorNames(), "The color of the text.", parent,
			OptionColors());
	}
	Settings::AddSlider(owner, category, KeyOf(options, kBackground), "Background opacity",
		&style.background, 0, BackgroundMax, BackgroundStep, "%",
		"How solid the panel behind the text is. At 0% there is none.", parent);
}

}
