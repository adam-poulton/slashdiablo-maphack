#include "SettingsRegistry.h"
#include <map>
#include "../../BH.h"
#include "../Module.h"

namespace Settings {
	// Function local rather than at file scope: modules register while they are
	// being loaded, and a container built by static initialisation in a DLL is one
	// more ordering question nobody wants to have to answer.
	static std::vector<Descriptor>& Store() {
		static std::vector<Descriptor> store;
		return store;
	}

	static unsigned int& VersionRef() {
		static unsigned int version = 0;
		return version;
	}

	static void Add(Descriptor descriptor) {
		Store().push_back(descriptor);
		VersionRef()++;
	}

	// The fields every kind shares, so each of the registration calls below says
	// only what is different about its own kind.
	static Descriptor Common(Kind kind, const std::string& owner,
			Section section, const std::string& key,
			const std::string& label, const std::string& help,
			const std::string& parent) {
		Descriptor descriptor;
		descriptor.kind = kind;
		descriptor.owner = owner;
		descriptor.section = section;
		descriptor.key = key;
		descriptor.label = label;
		descriptor.help = help;
		descriptor.parent = parent;
		return descriptor;
	}

	void AddBool(std::string owner, Section section, std::string key,
			std::string label, bool* value, std::string help,
			std::string parent) {
		Descriptor descriptor = Common(KindBool, owner, section, key, label, help, parent);
		descriptor.boolValue = value;
		Add(descriptor);
	}

	void AddToggle(std::string owner, Section section, std::string key,
			std::string label, Toggle* value, std::string help,
			std::string parent) {
		Descriptor descriptor = Common(KindToggle, owner, section, key, label, help, parent);
		descriptor.toggleValue = value;
		Add(descriptor);
	}

	void AddKey(std::string owner, Section section, std::string key,
			std::string label, unsigned int* value, std::string help,
			std::string parent) {
		Descriptor descriptor = Common(KindKey, owner, section, key, label, help, parent);
		descriptor.intValue = value;
		Add(descriptor);
	}

	void AddEnum(std::string owner, Section section, std::string key,
			std::string label, unsigned int* value,
			std::vector<std::string> options, std::string help,
			std::string parent, std::vector<TextColor> optionColors) {
		Descriptor descriptor = Common(KindEnum, owner, section, key, label, help, parent);
		descriptor.intValue = value;
		descriptor.options = options;
		descriptor.optionColors = optionColors;
		Add(descriptor);
	}

	void AddChoice(std::string owner, Section section, std::string key,
			std::string label, unsigned int* value, std::vector<std::string> options,
			std::vector<unsigned int> values, std::string help, std::string parent) {
		Descriptor descriptor = Common(KindEnum, owner, section, key, label, help, parent);
		descriptor.intValue = value;
		descriptor.options = options;
		descriptor.optionValues = values;
		Add(descriptor);
	}

	// The version is only bumped when the options actually differ, so a module
	// that refreshes them on every config reload does not make the settings window
	// rebuild itself for nothing.
	void SetOptions(std::string owner, std::string key,
			std::vector<std::string> options) {
		std::vector<Descriptor>& all = Store();
		for (unsigned int i = 0; i < all.size(); i++) {
			if (all[i].kind != KindEnum)
				continue;
			if (all[i].owner.compare(owner) != 0 || all[i].key.compare(key) != 0)
				continue;
			if (all[i].options == options)
				return;
			all[i].options = options;
			VersionRef()++;
			return;
		}
	}

	void AddSet(std::string owner, Section section, std::string key,
			std::string label, std::string* value, std::string unset,
			std::vector<std::string> options, std::vector<std::string> values,
			std::string help, std::string parent, bool searchable) {
		Descriptor descriptor = Common(KindSet, owner, section, key, label, help, parent);
		descriptor.textValue = value;
		descriptor.unset = unset;
		descriptor.options = options;
		descriptor.setValues = values;
		descriptor.searchable = searchable;
		Add(descriptor);
	}

	void SetChoices(std::string owner, std::string key,
			std::vector<std::string> options, std::vector<std::string> values) {
		std::vector<Descriptor>& all = Store();
		for (unsigned int i = 0; i < all.size(); i++) {
			if (all[i].kind != KindSet)
				continue;
			if (all[i].owner.compare(owner) != 0 || all[i].key.compare(key) != 0)
				continue;
			if (all[i].options == options && all[i].setValues == values)
				return;
			all[i].options = options;
			all[i].setValues = values;
			VersionRef()++;
			return;
		}
	}

	void AddColor(std::string owner, Section section, std::string key,
			std::string label, unsigned int* value, std::string help,
			std::string parent, MapIcon::Icon swatch, ColorOpacity opacity) {
		Descriptor descriptor = Common(KindColor, owner, section, key, label, help, parent);
		descriptor.intValue = value;
		descriptor.swatch = swatch;
		descriptor.opacityValue = opacity.percent;
		descriptor.opacitySteps = opacity.steps;
		Add(descriptor);
	}

	void AddNumber(std::string owner, Section section, std::string key,
			std::string label, unsigned int* value, unsigned int max,
			std::string help, std::string parent) {
		Descriptor descriptor = Common(KindNumber, owner, section, key, label, help, parent);
		descriptor.intValue = value;
		descriptor.numberMax = max;
		Add(descriptor);
	}

	void AddSlider(std::string owner, Section section, std::string key,
			std::string label, unsigned int* value, unsigned int min,
			unsigned int max, unsigned int step, Drawing::SliderUnit unit,
			std::string help, std::string parent, bool* onOff) {
		Descriptor descriptor = Common(KindSlider, owner, section, key, label, help, parent);
		descriptor.intValue = value;
		descriptor.boolValue = onOff;
		descriptor.numberMin = min;
		descriptor.numberMax = max;
		descriptor.numberStep = step;
		descriptor.unit = unit;
		Add(descriptor);
	}

	void AddText(std::string owner, Section section, std::string key,
			std::string label, std::string* value, unsigned int maxLength,
			std::string help, std::string parent) {
		Descriptor descriptor = Common(KindText, owner, section, key, label, help, parent);
		descriptor.textValue = value;
		descriptor.textMax = maxLength;
		Add(descriptor);
	}

	void AddMapIcon(std::string owner, Section section, std::string key,
			std::string label, MapIconStyle* value, MapIconOptions options,
			std::string help, std::string parent) {
		Descriptor descriptor = Common(KindMapIcon, owner, section, key, label, help, parent);
		descriptor.styleValue = value;
		descriptor.styleOptions = options;
		Add(descriptor);
	}

	void AddRecord(std::string owner, Section section, std::string key,
			std::string label, std::function<std::string()> write,
			std::function<void(const std::string&)> read, std::string help,
			std::string parent) {
		Descriptor descriptor = Common(KindRecord, owner, section, key, label, help, parent);
		descriptor.writeRecord = write;
		descriptor.readRecord = read;
		Add(descriptor);
	}

	// The text is the label: there is no value for a key to name, and a search
	// still has something to match on.
	void AddNote(std::string owner, Section section, std::string text) {
		Add(Common(KindNote, owner, section, "", text, "", ""));
	}

	void AddHudStyle(std::string owner, Section section, std::string key,
			std::string label, const HudStyle::Style* style, bool figures,
			std::string help, std::string parent) {
		Descriptor descriptor = Common(KindHudStyle, owner, section, key, label, help, parent);
		descriptor.hudStyle = style;
		descriptor.hudFigures = figures;
		Add(descriptor);
	}

	void AddLink(std::string owner, Section section, std::string label,
			std::string action, std::function<void()> open, std::string help) {
		Descriptor descriptor = Common(KindLink, owner, section, "", label, help, "");
		descriptor.action = action;
		descriptor.open = open;
		Add(descriptor);
	}

	const std::vector<Descriptor>& All() {
		return Store();
	}

	std::vector<const Descriptor*> In(Section section) {
		const std::vector<Descriptor>& all = Store();
		std::vector<const Descriptor*> found;
		for (unsigned int i = 0; i < all.size(); i++) {
			if (all[i].section == section)
				found.push_back(&all[i]);
		}
		return found;
	}

	unsigned int Version() {
		return VersionRef();
	}

	// A setting's value, whatever kind it is, in a form that can be compared and
	// kept. The kinds that address an unsigned int need one number; a Toggle needs
	// two, because rebinding its hotkey is a change as much as flipping it is; a
	// map icon needs one for each part of its style; a text setting needs the
	// string, which no number stands in for.
	struct Snapshot {
		std::vector<unsigned int> numbers;
		std::string text;
		bool operator!=(const Snapshot& other) const {
			return numbers != other.numbers || text.compare(other.text) != 0;
		}
		unsigned int At(unsigned int i) const {
			return i < numbers.size() ? numbers[i] : 0;
		}
	};

	static bool HasValue(const Descriptor& descriptor) {
		return descriptor.kind != KindNote && descriptor.kind != KindHudStyle &&
			descriptor.kind != KindLink;
	}

	static Snapshot Read(const Descriptor& descriptor) {
		Snapshot snapshot;
		switch (descriptor.kind) {
			case KindBool:
				if (descriptor.boolValue)
					snapshot.numbers.push_back(*descriptor.boolValue ? 1 : 0);
				break;
			case KindToggle:
				if (descriptor.toggleValue) {
					snapshot.numbers.push_back(descriptor.toggleValue->state ? 1 : 0);
					snapshot.numbers.push_back(descriptor.toggleValue->toggle);
				}
				break;
			case KindKey:
			case KindEnum:
			case KindNumber:
				if (descriptor.intValue)
					snapshot.numbers.push_back(*descriptor.intValue);
				break;
			// A colour's opacity is part of the same setting, as a slider's switch
			// is: taken and put back with the colour.
			case KindColor:
				if (descriptor.intValue)
					snapshot.numbers.push_back(*descriptor.intValue);
				if (descriptor.opacityValue)
					snapshot.numbers.push_back(*descriptor.opacityValue);
				break;
			// A slider's switch is part of the same setting, so flipping it is a
			// change like moving the rail is, and is taken and put back with it.
			case KindSlider:
				if (descriptor.intValue)
					snapshot.numbers.push_back(*descriptor.intValue);
				if (descriptor.boolValue)
					snapshot.numbers.push_back(*descriptor.boolValue ? 1 : 0);
				break;
			case KindMapIcon:
				if (descriptor.styleValue) {
					const MapIconStyle& style = *descriptor.styleValue;
					snapshot.numbers.push_back(style.icon);
					snapshot.numbers.push_back(style.size);
					snapshot.numbers.push_back(style.fillColor);
					snapshot.numbers.push_back(style.borderColor);
					snapshot.numbers.push_back(style.borderWidth);
					snapshot.numbers.push_back(style.line ? 1 : 0);
					snapshot.numbers.push_back(style.lineColor);
					snapshot.numbers.push_back(style.fillOpacity);
					snapshot.numbers.push_back(style.borderOpacity);
					snapshot.numbers.push_back(style.lineOpacity);
				}
				break;
			case KindText:
			case KindSet:
				if (descriptor.textValue)
					snapshot.text = *descriptor.textValue;
				break;
			case KindRecord:
				if (descriptor.writeRecord)
					snapshot.text = descriptor.writeRecord();
				break;
			default:
				break;
		}
		return snapshot;
	}

	// The inverse of Read, for putting a value back where it was.
	static void Restore(const Descriptor& descriptor, const Snapshot& snapshot) {
		switch (descriptor.kind) {
			case KindBool:
				if (descriptor.boolValue)
					*descriptor.boolValue = (snapshot.At(0) != 0);
				break;
			case KindToggle:
				if (descriptor.toggleValue) {
					descriptor.toggleValue->state = (snapshot.At(0) != 0);
					descriptor.toggleValue->toggle = snapshot.At(1);
				}
				break;
			case KindKey:
			case KindEnum:
			case KindNumber:
				if (descriptor.intValue)
					*descriptor.intValue = snapshot.At(0);
				break;
			case KindColor:
				if (descriptor.intValue)
					*descriptor.intValue = snapshot.At(0);
				if (descriptor.opacityValue)
					*descriptor.opacityValue = snapshot.At(1);
				break;
			case KindSlider:
				if (descriptor.intValue)
					*descriptor.intValue = snapshot.At(0);
				if (descriptor.boolValue)
					*descriptor.boolValue = (snapshot.At(1) != 0);
				break;
			case KindMapIcon:
				if (descriptor.styleValue) {
					MapIconStyle& style = *descriptor.styleValue;
					style.icon = snapshot.At(0);
					style.size = snapshot.At(1);
					style.fillColor = snapshot.At(2);
					style.borderColor = snapshot.At(3);
					style.borderWidth = snapshot.At(4);
					style.line = (snapshot.At(5) != 0);
					style.lineColor = snapshot.At(6);
					style.fillOpacity = snapshot.At(7);
					style.borderOpacity = snapshot.At(8);
					style.lineOpacity = snapshot.At(9);
				}
				break;
			case KindText:
			case KindSet:
				if (descriptor.textValue)
					*descriptor.textValue = snapshot.text;
				break;
			case KindRecord:
				if (descriptor.readRecord)
					descriptor.readRecord(snapshot.text);
				break;
			default:
				break;
		}
	}

	static std::vector<Snapshot>& Notified() {
		static std::vector<Snapshot> notified;
		return notified;
	}

	static std::vector<Snapshot>& Remembered() {
		static std::vector<Snapshot> remembered;
		return remembered;
	}

	// Settings registered since the last poll, which count as changed so that a
	// module is told about its own settings once without having to ask.
	static std::vector<bool>& Pending() {
		static std::vector<bool> pending;
		return pending;
	}

	void Poll() {
		std::vector<Descriptor>& all = Store();
		std::vector<Snapshot>& notified = Notified();
		std::vector<bool>& pending = Pending();

		if (notified.size() != all.size()) {
			notified.resize(all.size());
			pending.resize(all.size(), true);
		}

		// Gathered per module rather than reported one at a time, so a module that
		// answers a dozen of its settings with one action does that action once.
		std::map<std::string, std::vector<std::string>> changed;
		for (unsigned int i = 0; i < all.size(); i++) {
			if (!HasValue(all[i]))
				continue;
			Snapshot now = Read(all[i]);
			if (!pending[i] && !(now != notified[i]))
				continue;
			notified[i] = now;
			pending[i] = false;
			changed[all[i].owner].push_back(all[i].key);
		}

		for (std::map<std::string, std::vector<std::string>>::iterator it = changed.begin();
				it != changed.end(); ++it) {
			Module* module = BH::moduleManager->Get(it->first);
			if (module)
				module->OnSettingsChanged(it->second);
		}
	}

	// A setting registered since anything was remembered starts out matching
	// itself rather than counting as a change.
	static void SizeRemembered() {
		std::vector<Descriptor>& all = Store();
		std::vector<Snapshot>& remembered = Remembered();
		while (remembered.size() < all.size())
			remembered.push_back(Read(all[remembered.size()]));
	}

	static bool Covers(const Scope& scope, const Descriptor& descriptor) {
		return HasValue(descriptor) && (!scope || scope(descriptor));
	}

	void Remember(const Scope& scope) {
		SizeRemembered();
		std::vector<Descriptor>& all = Store();
		for (unsigned int i = 0; i < all.size(); i++) {
			if (Covers(scope, all[i]))
				Remembered()[i] = Read(all[i]);
		}
	}

	bool HasChanged(const Scope& scope) {
		SizeRemembered();
		std::vector<Descriptor>& all = Store();
		for (unsigned int i = 0; i < all.size(); i++) {
			if (Covers(scope, all[i]) && Read(all[i]) != Remembered()[i])
				return true;
		}
		return false;
	}

	void Persist() {
		// Asked whether or not anything changed: the config does nothing when
		// nothing differs from it, and it also covers the settings that are read
		// from it but never registered here, which the shadows know nothing about.
		BH::config->Write();
	}

	void MarkAllChanged() {
		std::vector<bool>& pending = Pending();
		pending.assign(Store().size(), true);
	}

	void Revert(const Scope& scope) {
		SizeRemembered();
		std::vector<Descriptor>& all = Store();
		for (unsigned int i = 0; i < all.size(); i++) {
			if (Covers(scope, all[i]))
				Restore(all[i], Remembered()[i]);
		}
		// Told rather than left to be noticed: putting a value back is as much a
		// change as moving it was, and the modules have to act on it. Which happens
		// on the next poll, on the game loop, rather than here on the input thread.
		MarkAllChanged();
	}
};
