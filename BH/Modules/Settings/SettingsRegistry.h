#pragma once
#include <functional>
#include <string>
#include <vector>
#include "../../Config.h"
#include "../../Constants.h"
#include "../../Drawing/MapIcon/MapIconStyle.h"
#include "../../Drawing/Molecules/Sliderhook/SliderRange.h"
#include "SettingsLayout.h"

namespace HudStyle {
	struct Style;
}

// Where modules say what their settings are, rather than drawing them.
//
// A module registers from OnLoad; the settings window reads the registry the
// first time it lays itself out. That is why this is a registry and not a call
// into the window: modules are loaded in alphabetical order, so a window that
// had to exist before the first registration would have to be named to sort
// first, and adding a module could silently reorder the settings.
//
// A descriptor says what a setting is, never what it looks like. Which section
// it is in is all it says of where it goes (see SettingsLayout.h); how wide it
// is, what its control is and how it reflows are the window's to decide - that
// is what makes the settings searchable and resizable at all.
namespace Settings {
	enum Kind {
		KindBool,		// a bool on its own, checkbox
		KindToggle,		// a Toggle: a checkbox and the hotkey that flips it
		KindKey,		// a hotkey with nothing to check
		KindEnum,		// an index into a list of options
		KindColor,
		KindNumber,		// a number typed into a box
		KindSlider,		// a number dragged along a rail
		KindText,		// a line of text typed into a box
		KindSet,		// any number of a list of options, kept as their values in a line of text
		KindNote,		// no value at all: something the panel has to say
		KindMapIcon,	// how a marker is drawn on the map: icon, size, colours, border, line
		KindRecord,		// a value in a shape of the module's own, kept as text
		KindHudStyle,	// no value of its own: how a HUD is written, which the settings under it set
		KindLink,		// no value at all: opens the window the rest of a feature is set in
	};

	// Which value pointer means anything follows from the kind. The hotkey, enum,
	// colour, number and slider kinds all address an unsigned int, which is what
	// the controls behind them take, so they share one pointer rather than having
	// five that are the same type.
	struct Descriptor {
		std::string owner;		// module name, for telling it what changed
		Section section;		// where it is shown
		std::string key;		// the config key, and what a search matches on
		std::string label;
		std::string help;		// optional, shown on hover
		std::string parent;		// key of the setting this one depends on
		Kind kind;

		// The value of a KindBool, and on a KindSlider the switch, which is a
		// second value of the same setting rather than one of its own.
		bool* boolValue;
		Toggle* toggleValue;
		unsigned int* intValue;
		std::string* textValue;				// KindText, KindSet
		std::vector<std::string> options;	// KindEnum, KindSet
		std::vector<TextColor> optionColors;	// KindEnum, what each is written in, empty for the usual
		std::vector<unsigned int> optionValues;	// KindEnum, the value of each, empty for its place in the list
		std::vector<std::string> setValues;	// KindSet, the value of each option, in lower case
		bool searchable;					// KindSet, whether its list has a search box
		std::string unset;					// KindSet, what its box says while nothing is chosen
		unsigned int numberMax;				// KindNumber/KindSlider ceiling, 0 for none
		unsigned int numberMin;				// KindSlider floor
		unsigned int numberStep;			// KindSlider, what one notch moves
		Drawing::SliderUnit unit;			// KindSlider, how the value is written
		unsigned int textMax;				// KindText, characters, 0 for no limit
		MapIcon::Icon swatch;				// KindColor, what the colour is shown as
		unsigned int* opacityValue;			// KindColor, NULL for a colour drawn only opaque
		Drawing::Opacity::Steps opacitySteps;	// KindColor, how finely the opacity is chosen
		MapIconStyle* styleValue;			// KindMapIcon
		MapIconOptions styleOptions;		// KindMapIcon, what can be changed about it
		std::function<std::string()> writeRecord;				// KindRecord
		std::function<void(const std::string&)> readRecord;	// KindRecord
		const HudStyle::Style* hudStyle;	// KindHudStyle, the style its row shows
		bool hudFigures;					// KindHudStyle, names with figures and not whole lines
		std::string action;					// KindLink, what its button says
		std::function<void()> open;			// KindLink

		Descriptor() : section(Section::Count), kind(KindBool), boolValue(NULL), toggleValue(NULL),
			intValue(NULL), textValue(NULL), searchable(false), numberMax(0), numberMin(0),
			numberStep(1), unit(""), textMax(0), swatch(MapIcon::Square),
			opacityValue(NULL), opacitySteps(Drawing::Opacity::Smooth),
			styleValue(NULL), hudStyle(NULL), hudFigures(true) {};
	};

	// A colour's opacity, in percent, and the steps it is chosen in: Smooth for a
	// colour drawn as lines, Quarters for one drawn as boxes (see Opacity.h).
	struct ColorOpacity {
		unsigned int* percent;
		Drawing::Opacity::Steps steps;

		ColorOpacity() : percent(NULL), steps(Drawing::Opacity::Smooth) {};
		ColorOpacity(unsigned int* percent, Drawing::Opacity::Steps steps) :
			percent(percent), steps(steps) {};
	};

	// Registration. The order settings are registered in is the order they are
	// shown in within their section, so a module lists a section's settings in
	// the order it wants them read. Two modules that name one section share it,
	// the one loaded first leading.
	//
	// A parent names another setting's key: this one belongs under it and means
	// nothing while it is off. Left empty for a setting that stands alone.
	void AddBool(std::string owner, Section section, std::string key,
		std::string label, bool* value, std::string help = "",
		std::string parent = "");

	void AddToggle(std::string owner, Section section, std::string key,
		std::string label, Toggle* value, std::string help = "",
		std::string parent = "");

	void AddKey(std::string owner, Section section, std::string key,
		std::string label, unsigned int* value, std::string help = "",
		std::string parent = "");

	// Options that are colours can each be written in one, so that the list shows
	// what it offers.
	void AddEnum(std::string owner, Section section, std::string key,
		std::string label, unsigned int* value, std::vector<std::string> options,
		std::string help = "", std::string parent = "",
		std::vector<TextColor> optionColors = std::vector<TextColor>());

	// A number picked from a few, each with a name: one that is only ever worth
	// setting to a round figure, or that has a value meaning something a number does
	// not say, such as no limit. The value is the number, and so is what the config
	// holds. The module makes sure it starts as one of them.
	void AddChoice(std::string owner, Section section, std::string key,
		std::string label, unsigned int* value, std::vector<std::string> options,
		std::vector<unsigned int> values, std::string help = "",
		std::string parent = "");

	// Replaces what a registered enum can be set to, for options that are not
	// known until they are looked for - the files in a folder, say. The value is
	// left where it is: what a position in the list means is the module's to say,
	// not the registry's.
	void SetOptions(std::string owner, std::string key,
		std::vector<std::string> options);

	// Any number of a list of options, each with a value: the setting is a line
	// of text naming the values of the ones chosen, as SettingsSet.h reads and
	// writes it, in the string the module reads its config into. `unset` is what
	// the box says while nothing is chosen. The options can be given later with
	// SetChoices, for ones not known until the game's tables are read; a value in
	// the line that no option has is kept. A list too long to scroll through is
	// searchable.
	void AddSet(std::string owner, Section section, std::string key,
		std::string label, std::string* value, std::string unset,
		std::vector<std::string> options, std::vector<std::string> values,
		std::string help = "", std::string parent = "", bool searchable = false);

	// Replaces what a registered set offers. The value is left where it is.
	void SetChoices(std::string owner, std::string key,
		std::vector<std::string> options, std::vector<std::string> values);

	// The swatch is what the colour is shown as beside its name: the shape it
	// colours on the map where it colours one, so it is seen as it will be drawn,
	// and a filled square for everything else.
	//
	// A colour with an opacity is one setting, as a slider with a switch is: the
	// opacity is chosen in the colour's picker, and changing it is a change to the
	// colour. The module reads and writes it under a config key of its own.
	void AddColor(std::string owner, Section section, std::string key,
		std::string label, unsigned int* value, std::string help = "",
		std::string parent = "", MapIcon::Icon swatch = MapIcon::Square,
		ColorOpacity opacity = ColorOpacity());

	// A ceiling of 0 means there is none. The window clamps to it as the box is
	// typed into, so a module does not have to watch its own setting for a value
	// it cannot use.
	void AddNumber(std::string owner, Section section, std::string key,
		std::string label, unsigned int* value, unsigned int max = 0,
		std::string help = "", std::string parent = "");

	// A number that can only ever be one of the values on its rail, which is what
	// makes it the kind to reach for wherever a value outside the range would
	// leave the setting unusable: a box finds out what was typed after the fact,
	// a slider cannot be given a value the module cannot act on.
	//
	// The step is what one notch of the wheel, one arrow key and one position on
	// the rail are all worth. A range that does not divide evenly by it still
	// reaches its maximum: the last notch is a short one rather than the rail
	// stopping below the top of the range.
	//
	// The unit is written after the value, so the number on screen says what it
	// is without the label having to carry it. SliderUnit::Seconds() is for a
	// value kept in milliseconds.
	//
	// A slider can carry a switch: a bool holding whether the setting applies at
	// all, with the rail inert and the readout saying Off while it is off. That is
	// one setting and so one row - a checkbox on a row of its own would leave the
	// rail beside it showing a number that is not in force - and the switch is what
	// names the row, so its box shares a column with every plain on/off setting.
	// The module still reads and writes the bool under a config key of its own;
	// the registry only draws it.
	void AddSlider(std::string owner, Section section, std::string key,
		std::string label, unsigned int* value, unsigned int min,
		unsigned int max, unsigned int step, Drawing::SliderUnit unit = "",
		std::string help = "", std::string parent = "",
		bool* onOff = NULL);

	// A line of text, of the kind Config::ReadString() reads: a game name, a
	// password, anything a module keeps as a std::string rather than a number. The
	// limit is in characters, 0 for none, and the window enforces it as the box is
	// typed into so a module never sees a value longer than it can use.
	//
	// The string the module already reads its config into, so saving is the config
	// writing back through the same pointer it read through.
	void AddText(std::string owner, Section section, std::string key,
		std::string label, std::string* value, unsigned int maxLength = 0,
		std::string help = "", std::string parent = "");

	// How a kind of marker is drawn on the map. Every part of the style is one
	// setting: changing the icon or the line is a change to it as changing its
	// colour is, and they are saved and put back together.
	//
	// The module binds the style to the Forge's file, with ForgeStore::BindStyle(),
	// which reads and writes it; the registry only says what it is and what of it
	// can be changed.
	void AddMapIcon(std::string owner, Section section, std::string key,
		std::string label, MapIconStyle* value, MapIconOptions options,
		std::string help = "", std::string parent = "");

	// A setting in a shape no other kind holds, such as a list a window of the
	// module's own edits. The registry knows nothing of the shape: write gives the
	// value as text, and read takes back text that write gave. That is all it needs
	// to tell that the value changed, to say so to the module, and to put it back
	// as it was. write is asked every frame, so it should cost little
	// while nothing has changed.
	//
	// Where the value is kept is the module's business, as it is for a map icon.
	void AddRecord(std::string owner, Section section, std::string key,
		std::string label, std::function<std::string()> write,
		std::function<void(const std::string&)> read, std::string help = "",
		std::string parent = "");

	// Something to say rather than something to set: a caveat, or what a gesture
	// does. A note carries no value and nothing can be bound to it, but it is
	// still a descriptor so that it wraps to the window and can be found by a
	// search, neither of which loose text drawn into a tab can do.
	void AddNote(std::string owner, Section section, std::string text);

	// How a HUD is written, as one row: it shows the style as the HUD draws it,
	// and opens the settings registered after it that name its key as their
	// parent, which are the parts of the style. The key is only that name:
	// nothing is kept under it. `figures` says the HUD writes names with figures,
	// each in a colour, and not whole lines in one.
	void AddHudStyle(std::string owner, Section section, std::string key,
		std::string label, const HudStyle::Style* style, bool figures,
		std::string help = "", std::string parent = "");

	// A way to the window the rest of a feature is set in: a name for what is
	// set there, and a button that opens the window, named as the Tools menu
	// names it. The button is no wider than a dropdown, so the row fits where
	// any other does. `open` is run with the handlers of other clicks, on the
	// game's own thread.
	void AddLink(std::string owner, Section section, std::string label,
		std::string action, std::function<void()> open, std::string help = "");

	const std::vector<Descriptor>& All();

	// A section's settings, in the order they were registered in.
	std::vector<const Descriptor*> In(Section section);

	// Bumped by every registration, so a panel that has already laid itself out
	// can tell it needs to again without comparing the whole registry.
	unsigned int Version();

	// Notices settings changing and tells the module that owns them.
	//
	// Polling rather than the controls reporting for themselves, because there are
	// three ways a setting changes and only one of them goes through a control:
	// the settings window, a hotkey pressed outside it, and a reload reading new
	// values into the same variables. One shadow copy per setting catches all
	// three; a callback on the control would catch the first only.
	//
	// Call from the game loop, never from drawing: what modules do in response
	// installs patches and resets caches, and that belongs on the thread the rest
	// of the game logic runs on.
	void Poll();

	// Which settings a window changes, for the calls below. An empty one is all of
	// them.
	typedef std::function<bool(const Descriptor&)> Scope;

	// Keeps the settings as they are now, for Revert() to go back to. A window
	// does this as it opens, and a reload does it for all of them.
	//
	// A second shadow, kept apart from the one Poll() uses: "changed since anyone
	// was told" and "changed since the window opened" are different questions.
	void Remember(const Scope& scope = Scope());

	// Whether any of them differs from what was remembered.
	bool HasChanged(const Scope& scope);

	// Writes the settings kept in the config to it, which is left alone where
	// nothing in it has changed. What the Forge styles is in files of its own,
	// which are written only when the player saves them there.
	void Persist();

	// Treats everything as changed, so the next poll tells every module. Used
	// once at startup, so a module applies its settings without having to do it
	// every frame in case they moved, and again after a reload.
	void MarkAllChanged();

	// Puts the settings back to what was remembered, and has the modules told so
	// they act on it. Only the settings registered here: a value read from the
	// config but never registered is not something this knows how to put back.
	void Revert(const Scope& scope);
};
