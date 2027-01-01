#pragma once
#include <atomic>
#include "../Module.h"
#include "PickupFlow.h"

// Pickup to cube: with the inventory closed, an item the character has no room
// for goes into the Horadric Cube instead of back on the ground.
class CubePickup : public Module {
	private:
		static bool enabled;
		static PickupFlow::Flow flow;

		// Set by OnGameJoin(), which runs on BH's own thread, and acted on by the
		// game loop, which is the thread the flow lives on.
		static std::atomic<bool> joined;

		static void ApplyPatch();

	public:
		CubePickup() : Module("Cube Pickup") {};

		void OnLoad();
		void OnUnload();
		void LoadConfig();
		void OnSettingsChanged(const vector<string>& keys);

		void OnGameJoin();
		void OnLoop();

		// The client is about to ask for an item on the ground, to the cursor or to
		// wherever the server finds room. Returns which of the two to ask for.
		static DWORD __stdcall ToCursor(DWORD itemId, DWORD toCursor);
};
