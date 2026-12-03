#pragma once

// The files BH keeps for itself, by their paths from BH::path.
//
// What a tool of BH's keeps goes in a folder of BH's own, named for the tool.
// The accounts stay out of it: they hold passwords in plain text, and the folder
// is what a player copies to another machine or hands to someone else.
namespace DataFiles {
	constexpr const char* Settings = "BH_settings.cfg";
	constexpr const char* DefaultSettings = "BH_Default.cfg";
	constexpr const char* Accounts = "BH_accounts.json";

	constexpr const char* ForgeMarkers = "BH\\forge-markers.json";
	constexpr const char* ForgeItems = "BH\\forge-items.json";
	constexpr const char* RaceRoutes = "BH\\race-routes.json";
	constexpr const char* RaceBests = "BH\\race-bests.json";
	constexpr const char* Sessions = "BH\\sessions\\";	// a folder, a file to a session
}
