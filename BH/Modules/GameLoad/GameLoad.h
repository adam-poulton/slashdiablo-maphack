#pragma once
#include "../Module.h"

// Takes time off what the game does between a game being asked for and its
// first frame: its lookups of text by key, and its reads of its archives.
class GameLoad : public Module {
public:
	GameLoad() : Module("Game Load") {};

	void OnLoad();
	void OnUnload();
	void LoadConfig();
	void OnSettingsChanged(const vector<string>& keys);
};
