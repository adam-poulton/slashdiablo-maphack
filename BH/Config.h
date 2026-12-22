#pragma once
#include <string>
#include <iostream>
#include <fstream>
#include <Windows.h>
#include <map>
#include <list>
#include "Common.h"

using namespace std;

struct Toggle {
	unsigned int toggle;
	bool state;
};

enum ConfigType {
	// A parsed entry starts here and stays here unless a Read* call claims it,
	// so HasChanged() skips keys that no module ever registered.
	CTNone,
	CTBoolean,
	CTString,
	CTInt,
	CTKey,
	CTToggle,
	CTArray,
	CTAssoc,
	CTAssocInt,
	CTAssocBool,
	CTNamed
};

class ConfigEntry {
public:
	ConfigType type = CTNone;
	std::string key;
	std::string value;
	std::string comment;
	int line = 0;
	void* pointer = NULL;
	Toggle* toggle = NULL;
	std::vector<std::string> names;	// CTNamed, what each value is written as
};

inline bool operator< (const ConfigEntry& lhs, const ConfigEntry& rhs) {
	// std::tuple's lexicographic ordering does all the actual work for you
	// and using std::tie means no actual copies are made
	return std::tie(lhs.value, lhs.key) < std::tie(rhs.value, rhs.key);
}


class Config {
private:
	std::string configName;
	std::map<std::string, ConfigEntry> contents;
	std::vector<ConfigEntry> ordered;	// every line, as the file has them

	static bool HasChanged(ConfigEntry entry, string& value);
	static bool StringToBool(std::string input);
public:
	Config(std::string name) : configName(name) {};

	//Parse the config file and store results
	bool Parse();
	bool Write();
	std::list<std::string> GetDefinedKeys();

	// Whether the file has a key, and whether it has it switched on. Neither takes
	// the key for a setting in use, so both are for one an older version kept.
	bool Has(const std::string& key) const;
	bool IsOn(const std::string& key) const;

	std::string GetConfigName();
	void SetConfigName(std::string name);

	//Functions to read values from the configuration
	bool				ReadBoolean(std::string key, bool& value);
	std::string			ReadString(std::string key, std::string& value);

	// The default is passed rather than taken from what the variable happens to
	// hold, and is not optional: a caller that has one has to say so, and one that
	// does not has to say that too. A number read from a file the user can edit is
	// exactly where a default that silently did not apply would go unnoticed.
	int					ReadInt(std::string key, int& value, int defaultValue);
	unsigned int    	ReadInt(std::string key, unsigned int& value, unsigned int defaultValue);
	unsigned int		ReadKey(std::string key, std::string toggle, unsigned int &value);

	// A value that is one of a list, kept as its position in the list and written
	// as its name, so the file says what it means. Names are read whatever their
	// case; one that is not in the list is the default.
	unsigned int		ReadNamed(std::string key, unsigned int& value,
							const std::vector<std::string>& names,
							unsigned int defaultValue);
	Toggle				ReadToggle(std::string key, std::string toggle, bool defaultState, Toggle& value);
	std::vector<string> ReadArray(std::string key, std::vector<string>& value);
	map<string, string> ReadAssoc(std::string key, std::map<string, string>& value);
	map<string, unsigned int> ReadAssoc(std::string key, std::map<string, unsigned int>& value);
	map<string, bool> ReadAssoc(std::string key, std::map<string, bool>& value);

	// Every entry of a key, in the order of the file, and where it is wanted the
	// number of the line each is on, counted from 1.
	vector<pair<string, string>> ReadMapList(std::string key, vector<pair<string,string>>& value,
		std::vector<int>* lines = NULL);
};