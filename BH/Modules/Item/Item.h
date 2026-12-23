/**
*
* Item.h
* BH: Copyright 2011 (C) McGod
* SlashDiablo Maphack: Copyright (C) SlashDiablo Community
*
*  This file is part of SlashDiablo Maphack.
*
*  SlashDiablo Maphack is free software: you can redistribute it and/or modify
*  it under the terms of the GNU Affero General Public License as published
*  by the Free Software Foundation, either version 3 of the License, or
*  (at your option) any later version.
*
*  This program is distributed in the hope that it will be useful,
*  but WITHOUT ANY WARRANTY; without even the implied warranty of
*  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*  GNU Affero General Public License for more details.
*
*  You should have received a copy of the GNU Affero General Public License
*  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*
* This file incorporates work covered by the following copyright and
* permission notice:
*
*   ==========================================================
*   D2Ex2
*   https://github.com/lolet/D2Ex2
*   ==========================================================
*   Copyright (c) 2011-2014 Bartosz Jankowski
*
*   Licensed under the Apache License, Version 2.0 (the "License");
*   you may not use this file except in compliance with the License.
*   You may obtain a copy of the License at
*
*   http://www.apache.org/licenses/LICENSE-2.0
*
*   Unless required by applicable law or agreed to in writing, software
*   distributed under the License is distributed on an "AS IS" BASIS,
*   WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
*   See the License for the specific language governing permissions and
*   limitations under the License.
*   ==========================================================
*
*/

#pragma once
#include <atomic>
#include "../Module.h"
#include "../../Constants.h"
#include "../../Config.h"
#include "../../Drawing.h"

struct UnitAny;

// The threshold is the tome quantity at or below which ground scrolls stay visible, so 19
// is the highest useful value: show scrolls only while a tome is not completely full.
#define TOME_MAX_SCROLLS 20
#define MAX_SCROLL_VISIBILITY_THRESHOLD (TOME_MAX_SCROLLS - 1)

// No tier of its own, so run details ping at whatever the item ping level is.
// Signed, since it has to be a value no tier can be.
#define TRACKER_PING_LEVEL_UNSET (-1)

class Item : public Module {
	private:
		static map<std::string, Toggle> Toggles;
		unsigned int showPlayer{};
		static UnitAny* viewingUnit;
		static unsigned int filterSourceSetting;
		static unsigned int filterLevelSetting;
		static unsigned int pingLevelSetting;
		static unsigned int announcedSetting;	// one of ItemAnnounce::Which
		static int trackerPingLevelSetting;
		static int statRangeColor;
		static unsigned int scrollVisibilityThreshold;

		// A menu has been drawn since the game loop last ran, so the game the
		// loop next runs in is a new one. Both are on the game's own thread.
		bool betweenGames;

		// Set by OnGameJoin(), which runs on BH's own thread, and acted on by the
		// loop.
		std::atomic<bool> joined;

		void ResetPatches();

		// Keeps the dropdown and the filter in step, each way round: the list of
		// filters is what the folder holds now, the position in it is whichever
		// filter is selected, and moving it reads that filter in.
		void RefreshFilterSources();
		void ApplyFilterSource();
	public:

		Item() : Module("Item"), betweenGames(true), joined(false) {};

		void OnLoad();
		void OnUnload();

		void LoadConfig();
		void RegisterSettings();

		void OnSettingsChanged(const vector<string>& keys);
		void OnGameJoin();

		void OnOOGDraw();
		void OnLoop();
		void OnKey(bool up, BYTE key, LPARAM lParam, bool* block);
		void OnLeftClick(bool up, unsigned int x, unsigned int y, bool* block);
		std::map<string, Toggle>* GetToggles() { return &Toggles; }

		static void __fastcall ItemNamePatch(wchar_t *name, UnitAny *item);
		static void __stdcall OnProperties(wchar_t *wTxt);
		static BOOL __stdcall OnDamagePropertyBuild(UnitAny* pItem, DamageStats* pDmgStats, int nStat, wchar_t* wOut);
		static void __stdcall OnPropertyBuild(wchar_t* wOut, int nStat, UnitAny* pItem, int nStatParam);

		static BOOL PermShowItemsPatch1();
		static BOOL PermShowItemsPatch2();
		static BOOL PermShowItemsPatch3();

		static UnitAny* GetViewUnit();

		static unsigned int GetFilterLevel() { return filterLevelSetting; }
		static unsigned int GetPingLevel() { return pingLevelSetting; }
		static unsigned int GetAnnounced() { return announcedSetting; }
		static unsigned int GetTrackerPingLevel() {
			return (trackerPingLevelSetting >= 0) ?
				(unsigned int)trackerPingLevelSetting : pingLevelSetting;
		}
		static unsigned int GetScrollVisibilityThreshold() { return scrollVisibilityThreshold; }

};

void ItemName_Interception();
void __fastcall GetProperties_Interception();
void GetItemPropertyStringDamage_Interception();
void GetItemPropertyString_Interception();
void ViewInventoryPatch1_ASM();
void ViewInventoryPatch2_ASM();
void ViewInventoryPatch3_ASM();

void PermShowItemsPatch1_ASM();
void PermShowItemsPatch2_ASM();
void PermShowItemsPatch3_ASM();
void PermShowItemsPatch4_ASM();

struct UnitItemInfo;

// reset all rule lookup caches
void ResetCaches();

