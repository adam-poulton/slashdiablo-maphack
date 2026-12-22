#include "Config.h"
#include "BH.h"
#include "ConfigText.h"
#include "WholeFile.h"
#include <algorithm>
#include <sstream>

static const char* const kLockTag = "settings";

/* Parse()
Parse the configuration file and stores the results in a key->value pair.
Can be called multiple times so you can reload the configuration.
*/
bool Config::Parse() {

	//If this is a config with a pre-set of values, can't parse!
	if (configName.length() == 0)
		return false;

	//Open the configuration file
	string text;
	if (WholeFile::Read(BH::path + configName, text) != WholeFile::Found::Text)
		return false;
	std::istringstream file(text);

	//Lock Critical Section then wipe contents incase we are reloading.
	contents.erase(contents.begin(), contents.end());
	ordered.clear();

	//Begin to loop the configuration file one line at a time.
	std::string line;
	int lineNo = 0;
	while (std::getline(file, line)) {
		lineNo++;
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		std::string comment;
		//Remove any comments from the config
		if (line.find("//") != string::npos) {
			comment = line.substr(line.find("//"));
			line = line.erase(line.find("//"));
		}

		//Insure we have something in the line now.
		if (line.length() == 0)
			continue;

		//Grab the Key and Value

		ConfigEntry entry;
		entry.line = lineNo;
		entry.key = Trim(line.substr(0, line.find_first_of(":")));
		entry.value = Trim(line.substr(line.find_first_of(":") + 1));

		entry.comment = line.substr(line.find_first_of(":") + 1, line.find(entry.value) - line.find_first_of(":") - 1);

		//Store them!
		contents.insert(pair<string, ConfigEntry>(entry.key, entry));
		ordered.push_back(entry);
	}
	return true;
}

// Only what this client changed is written, onto what the file says at that
// moment, so a setting another client saved since is kept. What could not be
// written stays changed, and is written by the next save.
bool Config::Write() {
	//If this is a config with a pre-set of values, can't parse!
	if (configName.length() == 0)
		return false;

	map<string, string> changed;
	for (map<string, ConfigEntry>::iterator it = contents.begin(); it != contents.end(); ++it) {
		string newValue;
		if (HasChanged((*it).second, newValue))
			changed[(*it).first] = newValue;
	}
	if (changed.empty())
		return true;

	const string path = BH::path + configName;
	WholeFile::Lock lock(kLockTag, path);
	string text;
	if (!lock.Taken() || WholeFile::Read(path, text) != WholeFile::Found::Text)
		return false;

	const string updated = ConfigText::Apply(text, changed);
	if (updated != text && !WholeFile::Write(path, updated))
		return false;

	for (map<string, string>::iterator it = changed.begin(); it != changed.end(); ++it)
		contents[(*it).first].value = (*it).second;
	return true;
}

std::string Config::GetConfigName() {
	return BH::path + configName;
}

void Config::SetConfigName(std::string name) {
	configName = name;
}

/* ReadBoolean(std::string key, bool value)
*	Reads in a boolean from the key-pair.
*/
bool Config::ReadBoolean(std::string key, bool& value) {
	//Check if configuration value exists
	if (contents.find(key) == contents.end()) {
		contents[key].key = key;
		contents[key].value = value ? "1" : "0";
	}

	contents[key].type = CTBoolean;
	contents[key].pointer = (void*)&value;

	//Convert string to boolean
	const char* szValue = contents[key].value.c_str();
	if ((_stricmp(szValue, "1") == 0) || (_stricmp(szValue, "y") == 0) || (_stricmp(szValue, "yes") == 0) || (_stricmp(szValue, "true") == 0))
		value = true;
	else
		value = false;
	return value;
}

/* ReadInt(std::string key, int value)
*	Reads in a decimal or hex(which is converted to decimal) from the key-pair.
*/
int Config::ReadInt(std::string key, int& value, int defaultValue) {
	//Check if configuration value exists
	if (contents.find(key) == contents.end()) {
		contents[key].key = key;
		contents[key].value = to_string(defaultValue);
	}

	contents[key].type = CTInt;
	contents[key].pointer = (void*)&value;

	if (!contents[key].value.find("0x")) {
		from_string<int>(value, contents[key].value, std::hex);
	}
	else {
		from_string<int>(value, contents[key].value, std::dec);
	}
	return value;
}

/* ReadInt(std::string key, int value)
*	Reads in a decimal or hex(which is converted to decimal) from the key-pair.
*/
unsigned int Config::ReadInt(std::string key, unsigned int& value, unsigned int defaultValue) {
	//Check if configuration value exists
	if (contents.find(key) == contents.end()) {
		contents[key].key = key;
		contents[key].value = to_string(defaultValue);
	}

	contents[key].type = CTInt;
	contents[key].pointer = &value;

	if (!contents[key].value.find("0x")) {
		from_string<unsigned int>(value, contents[key].value, std::hex);
	}
	else {
		from_string<unsigned int>(value, contents[key].value, std::dec);
	}
	return value;
}

std::string Config::ReadString(std::string key, std::string &value) {
	//Check if configuration value exists
	if (contents.find(key) == contents.end())
	{
		contents[key].key = key;
		contents[key].value = value;
	}

	contents[key].pointer = &value;
	contents[key].type = CTString;

	value = contents[key].value;
	return value;
}

/* ReadToggle(std::string key, std::string toggle, bool state)
*	Reads in a toggle from the key->pair
*	Config Example:
*		Key: True, VK_A
*/
Toggle Config::ReadToggle(std::string key, std::string toggle, bool state, Toggle& value) {
	//Check if configuration value exists.
	Toggle ret;
	if (contents.find(key) == contents.end()) {
		contents[key].key = key;
		contents[key].value = ((state) ? "True, " : "False, ") + toggle;
	}

	contents[key].toggle = &value;
	contents[key].type = CTToggle;

	ret.toggle = GetKeyCode(Trim(contents[key].value.substr(contents[key].value.find_first_of(",") + 1)).c_str()).value;
	ret.state = StringToBool(Trim(contents[key].value.substr(0, contents[key].value.find_first_of(","))));

	value = ret;
	return ret;
}

/* ReadKey(std::string key, std::string toggle)
*	Reads in a key from the key->pair.
*/
unsigned int Config::ReadNamed(std::string key, unsigned int& value,
		const std::vector<std::string>& names, unsigned int defaultValue) {
	if (defaultValue >= names.size())
		defaultValue = 0;
	if (contents.find(key) == contents.end()) {
		contents[key].key = key;
		contents[key].value = names.empty() ? "" : names[defaultValue];
	}

	contents[key].type = CTNamed;
	contents[key].pointer = &value;
	contents[key].names = names;

	value = defaultValue;
	std::string stored = Trim(contents[key].value);
	for (unsigned int i = 0; i < names.size(); i++) {
		if (_stricmp(stored.c_str(), names[i].c_str()) == 0) {
			value = i;
			break;
		}
	}
	return value;
}

unsigned int Config::ReadKey(std::string key, std::string toggle, unsigned int &value) {
	//Check if configuration value exists.
	if (contents.find(key) == contents.end()) {
		contents[key].key = key;
		contents[key].value = toggle;
	}

	contents[key].pointer = &value;
	contents[key].type = CTKey;

	//Grab the proper key code and make s ure it's valid
	KeyCode ret = GetKeyCode(contents[key].value.c_str());
	if (ret.value == 0) {
		value = GetKeyCode(toggle.c_str()).value;
	}
	value = ret.value;

	return ret.value;
}

/* ReadArray(std::string key)
*	Reads in a index-based array from the array
*/
vector<string> Config::ReadArray(std::string key, vector<string> &value) {
	int currentIndex = 0;
	value.clear();
	while (true) {
		stringstream index;
		index << currentIndex;
		string currentKey = key + "[" + index.str() + "]";
		if (contents.find(currentKey) == contents.end())
			break;
		value.push_back(contents[currentKey].value);
		contents[currentKey].pointer = &value;
		contents[currentKey].type = CTArray;
		currentIndex++;
	}
	return value;
}

/* ReadGroup(std::string key)
*	Reads in a map from the key->pair
*	Config Example:
*		Value[Test]: 0
*		Value[Pickles]: 1
*/
map<string, string> Config::ReadAssoc(std::string key, map<string, string> &value) {

	for (map<string, ConfigEntry>::iterator it = contents.begin(); it != contents.end(); it++) {
		if (!(*it).first.find(key + "[")) {
			pair<string, string> assoc;
			//Pull the value from between the []'s
			assoc.first = (*it).first.substr((*it).first.find("[") + 1, (*it).first.length() - (*it).first.find("[") - 2);
			// Check if key is already defined in map
			if (value.find(assoc.first) == value.end()) {
				assoc.second = (*it).second.value;
				value.insert(assoc);
			}
			else {
				value[assoc.first] = (*it).second.value;
			}

			(*it).second.pointer = &value;
			(*it).second.type = CTAssoc;
		}
	}

	return value;
}

map<string, bool> Config::ReadAssoc(std::string key, map<string, bool> &value) {

	for (map<string, ConfigEntry>::iterator it = contents.begin(); it != contents.end(); it++) {
		if (!(*it).first.find(key + "[")) {
			pair<string, bool> assoc;
			assoc.first = (*it).first.substr((*it).first.find("[") + 1, (*it).first.length() - (*it).first.find("[") - 2);
			transform(assoc.first.begin(), assoc.first.end(), assoc.first.begin(), ::tolower);

			if (value.find(assoc.first) == value.end()) {
				assoc.second = StringToBool((*it).second.value);
				value.insert(assoc);
			}
			else {
				value[assoc.first] = StringToBool((*it).second.value);
			}

			(*it).second.pointer = &value;
			(*it).second.type = CTAssocBool;
		}
	}

	return value;
}

map<string, unsigned int> Config::ReadAssoc(std::string key, map<string, unsigned int> &value) {

	for (map<string, ConfigEntry>::iterator it = contents.begin(); it != contents.end(); it++) {
		if ((*it).first.find(key + "[") != string::npos) {
			pair<string, unsigned int> assoc;
			//Pull the value from between the []'s
			assoc.first = (*it).first.substr((*it).first.find("[") + 1, (*it).first.length() - (*it).first.find("[") - 2);
			//Simply store the value that was after the :
			if ((*it).second.value.find("0x") != string::npos)
				from_string<unsigned int>(assoc.second, (*it).second.value, std::hex);
			else
				from_string<unsigned int>(assoc.second, (*it).second.value, std::dec);

			if (value.find(assoc.first) == value.end()) {
				value.insert(assoc);
			}
			else {
				value[assoc.first] = assoc.second;
			}

			(*it).second.pointer = &value;
			(*it).second.type = CTAssocInt;
		}
	}

	return value;
}

vector<pair<string, string>> Config::ReadMapList(std::string key, vector<pair<string, string>>& values,
		std::vector<int>* lines) {

	for (const ConfigEntry& entry : ordered) {
		if (!entry.key.find(key + "[")) {
			pair<string, string> assoc;
			//Pull the value from between the []'s
			assoc.first = entry.key.substr(entry.key.find("[") + 1, entry.key.length() - entry.key.find("[") - 2);
			//Also store the value
			assoc.second = entry.value;
			values.push_back(assoc);
			if (lines)
				lines->push_back(entry.line);
		}
	}

	return values;
}

list<string> Config::GetDefinedKeys() {
	std::list<string> ret;

	for (map<string, ConfigEntry>::iterator it = contents.begin(); it != contents.end(); it++) {
		string key = (*it).first;

		if (key.find("[") != string::npos)
			key = key.substr(0, key.find("["));

		ret.push_back(key);
	}
	ret.unique();
	return ret;
}

bool Config::Has(const std::string& key) const {
	return contents.find(key) != contents.end();
}

bool Config::IsOn(const std::string& key) const {
	map<string, ConfigEntry>::const_iterator it = contents.find(key);
	if (it == contents.end())
		return false;
	const string& value = it->second.value;
	return StringToBool(Trim(value.substr(0, value.find_first_of(","))));
}

bool Config::HasChanged(ConfigEntry entry, string& value) {
	if (entry.type != CTToggle && entry.pointer == NULL)
		return false;

	switch (entry.type) {
	case CTBoolean: {
		bool currentBool = *((bool*)entry.pointer);
		bool storedBool = StringToBool(entry.value);

		if (storedBool == currentBool)
			return false;

		value = currentBool ? "True" : "False";
		return true;
	}
	case CTInt: {
		int currentInt = *((int*)entry.pointer);

		int storedInt = 0;
		std::stringstream stream;
		bool hex = false;
		if (entry.value.find("0x") != string::npos) {
			from_string<int>(storedInt, entry.value, std::hex);
			stream << std::hex;
			hex = true;
		}
		else {
			from_string<int>(storedInt, entry.value, std::dec);
		}

		if (currentInt == storedInt)
			return false;

		stream << currentInt;
		value = ((hex) ? "0x" : "") + stream.str();
		return true;
	}
	case CTString: {
		string currentString = *((string*)entry.pointer);

		if (currentString.compare(entry.value) == 0)
			return false;

		value = currentString;
		return true;
	}
	case CTArray: {
		vector<string> valTest = *((vector<string>*)entry.pointer);
		string ind = entry.key.substr(entry.key.find("[") + 1, entry.key.length() - entry.key.find("[") - 2);
		unsigned int index = atoi(ind.c_str());

		if (index >= valTest.size()) {
			value = "";
			return true;
		}

		string currentString = valTest.at(index);

		if (currentString.compare(entry.value) == 0)
			return false;

		value = currentString;
		return true;
	}

	case CTAssoc: {
		string assocKey = entry.key.substr(entry.key.find("[") + 1, entry.key.length() - entry.key.find("[") - 2);
		map<string, string> valTest = *((map<string, string>*)entry.pointer);

		string currentString = valTest[assocKey];

		if (currentString.compare(entry.value) == 0)
			return false;

		value = currentString;
		return true;
	}
	case CTAssocBool: {
		string assocKey = entry.key.substr(entry.key.find("[") + 1, entry.key.length() - entry.key.find("[") - 2);
		transform(assocKey.begin(), assocKey.end(), assocKey.begin(), ::tolower);
		map<string, bool> valTest = *((map<string, bool>*)entry.pointer);

		bool currentBool = valTest[assocKey];

		if (currentBool == StringToBool(entry.value))
			return false;

		value = currentBool ? "True" : "False";
		return true;
	}
	case CTAssocInt: {
		string assocKey = entry.key.substr(entry.key.find("[") + 1, entry.key.length() - entry.key.find("[") - 2);
		map<string, unsigned int> valTest = *((map<string, unsigned int>*)entry.pointer);
		int currentInt = valTest[assocKey];

		int storedInt = 0;
		std::stringstream stream;
		bool hex = false;
		if (entry.value.find("0x") != string::npos) {
			from_string<int>(storedInt, entry.value, std::hex);
			stream << std::hex;
			hex = true;
		}
		else {
			from_string<int>(storedInt, entry.value, std::dec);
		}

		if (currentInt == storedInt)
			return false;

		stream << currentInt;
		value = ((hex) ? "0x" : "") + stream.str();
		return true;
	}
	case CTToggle: {
		unsigned int toggle = GetKeyCode(Trim(entry.value.substr(entry.value.find_first_of(",") + 1)).c_str()).value;
		bool state = StringToBool(Trim(entry.value.substr(0, entry.value.find_first_of(","))));

		if (entry.toggle->toggle == toggle && entry.toggle->state == state)
			return false;

		stringstream stream;
		KeyCode newKey = GetKeyCode(entry.toggle->toggle);

		stream << ((entry.toggle->state) ? "True" : "False") << ", " << newKey.name;

		value = stream.str();
		return true;
	}
	case CTNamed: {
		unsigned int current = *((unsigned int*)entry.pointer);
		if (current >= entry.names.size())
			return false;
		if (_stricmp(Trim(entry.value).c_str(), entry.names[current].c_str()) == 0)
			return false;
		value = entry.names[current];
		return true;
	}
	case CTKey: {
		unsigned int currentKey = *((unsigned int*)entry.pointer);
		KeyCode code = GetKeyCode(entry.value.c_str());

		if (code.value == currentKey)
			return false;

		KeyCode newCode = GetKeyCode(currentKey);
		value = newCode.name;
		return true;
	}
	}
	return false;
}

bool Config::StringToBool(std::string input) {
	const char* boolStr = input.c_str();
	return (_stricmp(boolStr, "1") == 0) || (_stricmp(boolStr, "y") == 0) || (_stricmp(boolStr, "yes") == 0) || (_stricmp(boolStr, "true") == 0);
}
