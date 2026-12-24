#pragma once
#include "../Module.h"

// Takes time off what the game does between a game being asked for and its
// first frame, and off the frames in which it meets something it has not drawn
// yet: its lookups of text by key, and finding and reading files in its archives.
class GameLoad : public Module {
public:
	GameLoad() : Module("Game Load") {};

	void OnLoad();
	void OnUnload();
	void LoadConfig();
	void OnSettingsChanged(const vector<string>& keys);
	void MpqLoaded();
	void OnLoop();
	void OnGameExit();
};
