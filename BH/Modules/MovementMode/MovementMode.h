#pragma once
#include "../Module.h"
#include "../../D2Structs.h"

// Movement mode: a click on the game world that goes where it landed, whatever
// is under the cursor. A left click walks there while the mode's key is held,
// and a right click teleports there where that is switched on.
class MovementMode : public Module {
	private:
		static unsigned int moveKey;
		static bool teleportToCursor;

		static void ApplyPatch();
		static bool Held();
		static unsigned int RightSkill();

	public:
		MovementMode() : Module("Movement Mode") {};

		void OnLoad();
		void OnUnload();
		void LoadConfig();
		void OnSettingsChanged(const vector<string>& keys);

		void OnKey(bool up, BYTE key, LPARAM lParam, bool* block);

		// Stands in for D2CLIENT_GetSelectedUnit in the client's click function,
		// and is handed that function's own button and where it keeps its flags.
		static UnitAny* __stdcall ClickTarget(DWORD button, DWORD* flags);
};
