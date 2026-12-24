#pragma once
#include "../Module.h"
#include "../../Config.h"

// Keeps a skill in use for as long as it is held, from its hotkey or from its
// mouse button.
//
// From a hotkey: a skill key still puts its skill on its mouse button as the
// game has it do, and then uses it at the cursor for as long as the key is
// held, as that button held down would. A key pressed over a held one takes its
// place until it comes up, and the held one's skill then carries on.
//
// From a mouse button: the game uses the skill itself, and stops taking targets
// once a click has landed on open ground. A held cast, of either kind, is given
// what is under the cursor again on every pass. A skill that needs a corpse is
// given the nearest one when the cursor is not on one, and a buff cast on allies
// goes round them, those without it first.
class QuickCast : public Module {
	private:
		Toggle keys;
		Toggle mouse;
		bool corpses;
		bool allies;

		void Apply();

	public:
		QuickCast() : Module("Quick Cast"), corpses(true), allies(true) {};

		void OnLoad();
		void OnUnload();
		void LoadConfig();
		void OnSettingsChanged(const vector<string>& changed);

		void OnGameJoin();
		void OnKey(bool up, BYTE key, LPARAM lParam, bool* block);
};
