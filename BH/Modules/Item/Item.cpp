/**
 *
 * Item.cpp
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

#include "Item.h"
#include "../Settings/SettingsRegistry.h"
#include "../Window/WindowModule.h"
#include "../../D2Ptrs.h"
#include "../../D2Strings.h"
#include "../../BH.h"
#include "../../FilterSource.h"
#include "../../D2Stubs.h"
#include "ItemDisplay.h"
#include "ItemCapture.h"
#include "ItemFactsLive.h"
#include "SoundPlayer.h"
#include "TooltipStatRange.h"
#include "../Forge/ForgeFile.h"
#include "../../MPQInit.h"
#include "lrucache.hpp"
#include <algorithm>

// What the item filter's section of its file is called.
static const char* const ItemsTab = "items";

ItemsTxtStat* GetAllStatModifier(ItemsTxtStat* pStats, int nStats, int nStat, int nStatParam, ItemsTxtStat* pOrigin);
ItemsTxtStat* GetItemsTxtStatByMod(ItemsTxtStat* pStats, int nStats, int nStat, int nStatParam);
RunesTxt* GetRunewordTxtById(int rwId);

map<std::string, Toggle> Item::Toggles;
unsigned int Item::filterSourceSetting = 0;
unsigned int Item::filterLevelSetting = 0;
unsigned int Item::pingLevelSetting = 0;
int Item::trackerPingLevelSetting = TRACKER_PING_LEVEL_UNSET;
int Item::statRangeColor = TextColor::DarkGreen;
unsigned int Item::scrollVisibilityThreshold = MAX_SCROLL_VISIBILITY_THRESHOLD;
UnitAny* Item::viewingUnit;

Patch* itemNamePatch = new Patch(Call, D2CLIENT, { 0x92366, 0x96736 }, (int)ItemName_Interception, 6);
Patch* itemPropertiesPatch = new Patch(Jump, D2CLIENT, { 0x5612C, 0x2E3FC }, (int)GetProperties_Interception, 6);
Patch* itemPropertyStringDamagePatch = new Patch(Call, D2CLIENT, { 0x55D7B, 0x2E04B }, (int)GetItemPropertyStringDamage_Interception, 5);
Patch* itemPropertyStringPatch = new Patch(Call, D2CLIENT, { 0x55D9D, 0x2E06D }, (int) GetItemPropertyString_Interception, 5);
Patch* viewInvPatch1 = new Patch(Call, D2CLIENT, { 0x953E2, 0x997B2 }, (int)ViewInventoryPatch1_ASM, 6);
Patch* viewInvPatch2 = new Patch(Call, D2CLIENT, { 0x94AB4, 0x98E84 }, (int)ViewInventoryPatch2_ASM, 6);
Patch* viewInvPatch3 = new Patch(Call, D2CLIENT, { 0x93A6F, 0x97E3F }, (int)ViewInventoryPatch3_ASM, 5);

//ported to 1.13c/d from https://github.com/jieaido/d2hackmap/blob/master/PermShowItem.cpp
Patch* permShowItems1 = new Patch(Call, D2CLIENT, { 0xC3D4E, 0x1D74E }, (int)PermShowItemsPatch1_ASM, 6);
Patch* permShowItems2 = new Patch(Call, D2CLIENT, { 0xC0E9A, 0x1A89A }, (int)PermShowItemsPatch1_ASM, 6);
Patch* permShowItems3 = new Patch(Call, D2CLIENT, { 0x59483, 0x4EA13 }, (int)PermShowItemsPatch2_ASM, 6);
Patch* permShowItems4 = new Patch(Call, D2CLIENT, { 0x5908A, 0x4E61A }, (int)PermShowItemsPatch3_ASM, 6);
Patch* permShowItems5 = new Patch(Call, D2CLIENT, { 0xA6BA3, 0x63443 }, (int)PermShowItemsPatch4_ASM, 6);

using namespace Drawing;

void Item::OnLoad() {
	LoadConfig();

	viewInvPatch1->Install();
	viewInvPatch2->Install();
	viewInvPatch3->Install();

	permShowItems1->Install();
	permShowItems2->Install();
	permShowItems3->Install();
	permShowItems4->Install();
	permShowItems5->Install();

	itemPropertiesPatch->Install();
	itemPropertyStringDamagePatch->Install();
	itemPropertyStringPatch->Install();

	// itemNamePatch is left to ResetPatches, which the first settings poll runs
	// before any item name is drawn.

	RegisterSettings();
}

void ResetCaches() {
	ResetItemVerdicts();
}

void Item::OnSettingsChanged(const vector<string>& keys) {
	if (std::find(keys.begin(), keys.end(), "Item Filter") != keys.end())
		ApplyFilterSource();
	ResetPatches();
	ResetCaches();
	ItemCapture::SettingsChanged();
	if (Toggles["Advanced Item Display"].state)
		ItemDisplay::InitializeItemRules();
}

void Item::OnGameJoin() {

	// reset the item name cache upon joining games
	// (GUIDs not unique across games)
	ResetCaches();
	OnLoop();
	if (ItemDisplay::UntestedSettingsUsed()) {
		PrintText(10, "Warning - using experimental config settings");
	}
}

void Item::LoadConfig() {
	BH::config->ReadToggle("Always Show Items", "None", false, Toggles["Always Show Items"]);
	BH::config->ReadToggle("Advanced Item Display", "None", false, Toggles["Advanced Item Display"]);
	BH::config->ReadToggle("Item Drop Notifications", "None", false, Toggles["Item Drop Notifications"]);
	BH::config->ReadToggle("Item Close Notifications", "None", false, Toggles["Item Close Notifications"]);
	BH::config->ReadToggle("Item Detailed Notifications", "None", false, Toggles["Item Detailed Notifications"]);
	BH::config->ReadToggle("Verbose Notifications", "None", false, Toggles["Verbose Notifications"]);
	BH::config->ReadToggle("Allow Unknown Items", "None", false, Toggles["Allow Unknown Items"]);
	BH::config->ReadToggle("Suppress Invalid Stats", "None", false, Toggles["Suppress Invalid Stats"]);
	BH::config->ReadToggle("Always Show Item Stat Ranges", "None", true, Toggles["Always Show Item Stat Ranges"]);
	BH::config->ReadToggle("Hide Redundant Scrolls", "None", false, Toggles["Hide Redundant Scrolls"]);
	BH::config->ReadToggle("Hide Redundant Gold Piles", "None", false, Toggles["Hide Redundant Gold Piles"]);
	RefreshFilterSources();
	// Read again rather than remembered, as the filters are, so a sound dropped
	// in the folder is there to be chosen after a reload.
	SoundPlayer::FindFiles();
	BH::config->ReadInt("Filter Level", filterLevelSetting, 0);
	BH::config->ReadInt("Ping Level", pingLevelSetting, 0);
	BH::config->ReadInt("Run Details Ping Level", trackerPingLevelSetting,
		TRACKER_PING_LEVEL_UNSET);
	BH::config->ReadInt("Stat Range Color", statRangeColor, TextColor::DarkGreen);
	BH::config->ReadInt("Scroll Visibility Threshold", scrollVisibilityThreshold,
		MAX_SCROLL_VISIBILITY_THRESHOLD);
	if (scrollVisibilityThreshold > MAX_SCROLL_VISIBILITY_THRESHOLD)
		scrollVisibilityThreshold = MAX_SCROLL_VISIBILITY_THRESHOLD;
	ItemCapture::LoadConfig();

	BH::config->ReadBoolean("Use Forge Item Rules", ItemDisplay::ForgeEnabled());
	BH::config->ReadBoolean("Item Drop Sounds", ItemDisplay::DropSoundsEnabled());
	// Bound each time the config is read: reading the file again forgets what
	// was bound to it. A list the file does not hold is the list as it starts.
	ForgeStore& forge = BH::itemForge->GetStore();
	for (int i = 0; i < ItemForge::Shared::ListCount; i++) {
		ItemForge::Shared::List list = (ItemForge::Shared::List)i;
		forge.BindValue(ItemsTab, ItemForge::Shared::ListKey(list),
			[list]() { return ItemDisplay::ForgeFilter().ListJson(list); },
			[list](const std::string* stored) {
				ItemDisplay::ForgeFilter().SetListJson(list, stored);
			},
			[list]() { return ItemDisplay::ForgeFilter().IsDefault(list); });
	}

	ItemDisplay::UninitializeItemRules();

	//InitializeMPQData();

	BH::config->ReadKey("Show Players Gear", "VK_0", showPlayer);
}

// The folder is read again rather than remembered, so a filter dropped in beside
// the others is there to be chosen after a reload without restarting the game.
void Item::RefreshFilterSources() {
	std::vector<std::string> sources = FilterSource::Options(BH::itemFilterSource);
	Settings::SetOptions(GetName(), "Item Filter", sources);

	filterSourceSetting = 0;
	for (unsigned int i = 0; i < sources.size(); i++) {
		if (sources[i].compare(BH::itemFilterSource) == 0) {
			filterSourceSetting = i;
			break;
		}
	}
}

void Item::ApplyFilterSource() {
	std::vector<std::string> sources = FilterSource::Options(BH::itemFilterSource);
	if (filterSourceSetting >= sources.size())
		return;
	if (sources[filterSourceSetting].compare(BH::itemFilterSource) == 0)
		return;

	BH::SelectItemFilter(sources[filterSourceSetting]);
	// Dropped rather than reread here: the caller puts the rules back once the
	// rest of what a settings change resets has been reset.
	ItemDisplay::UninitializeItemRules();
}

void Item::ResetPatches() {
	//todo figure out a way to not have to install/remove the patches onloop
	//we only remove it because one of them will break being able to not
	//target monsters with your normal show items key.
	if (Toggles["Always Show Items"].state) {
		permShowItems1->Install();
		permShowItems2->Install();
		permShowItems3->Install();
		permShowItems4->Install();
		permShowItems5->Install();
	} else {
		permShowItems1->Remove();
		permShowItems2->Remove();
		permShowItems3->Remove();
		permShowItems4->Remove();
		permShowItems5->Remove();
	}

	// Nothing else customises item names, so the hook is only worth having while
	// the display rules are on.
	if (Toggles["Advanced Item Display"].state) {
		itemNamePatch->Install();
	} else {
		itemNamePatch->Remove();
	}
}

// Whichever of the input box and the config value changed last wins, so the box follows a
// config reload. Non-numeric text is ignored, leaving a half-typed box harmless.
void Item::RegisterSettings() {
	Settings::AddToggle(GetName(), Settings::Section::ItemsFilter, "Advanced Item Display",
		"Advanced item display", &Toggles["Advanced Item Display"],
		"Applies the item display rules from the filter source, and shows the item "
		"and affix level in an item's properties.");
	Settings::AddEnum(GetName(), Settings::Section::ItemsFilter, "Item Filter", "Filter source",
		&filterSourceSetting, FilterSource::Options(BH::itemFilterSource),
		"Which file the item display rules are read from: the one BH ships with, "
		"or any .cfg in the filters folder.");
	Settings::AddBool(GetName(), Settings::Section::ItemsFilter, "Use Forge Item Rules",
		"Use Forge item rules", &ItemDisplay::ForgeEnabled(),
		"Puts every item to the rules made in the Forge before the filter source's. "
		"An item a Forge rule claims is shown or hidden by that rule alone. Off, "
		"every item is the filter source's.", "Advanced Item Display");
	Settings::AddBool(GetName(), Settings::Section::ItemsFilter, "Item Drop Sounds",
		"Drop sounds", &ItemDisplay::DropSoundsEnabled(),
		"Plays the sound a Forge rule or its tier gives an item as the item drops. "
		"When several drop at once only the best tier's is played.",
		"Use Forge Item Rules");
	Settings::AddLink(GetName(), Settings::Section::ItemsFilter, "Forge item rules",
		"Open Forge", [] { WindowModule::OpenTool("Forge", "Items"); },
		"The rules, tiers and names are made on the Items tab of the Forge.");
	// Not shown in the settings window, which does not list the Forge's tabs:
	// registered so that an edit in the Forge is unsaved work and can be put back.
	Settings::AddRecord(GetName(), Settings::Section::ForgeItems,
		std::string(ItemsTab) + ".filter", "Filter",
		[]() { return ItemDisplay::ForgeFilter().Json(); },
		[](const std::string& text) { ItemDisplay::ForgeFilter().SetJson(text); },
		"", "Advanced Item Display");
	Settings::AddEnum(GetName(), Settings::Section::ItemsFilter, "Filter Level", "Filter level",
		&filterLevelSetting,
		{ "0 - None", "1 - Minimal", "2 - Moderate", "3 - Aggressive" },
		"How much of what drops is hidden, as the filter source defines it.");
	Settings::AddEnum(GetName(), Settings::Section::ItemsFilter, "Ping Level", "Ping tiers <=",
		&pingLevelSetting, { "0", "1", "2", "3", "4", "5", "6" },
		"The highest tier that is still pinged.");

	Settings::AddToggle(GetName(), Settings::Section::ItemsGround, "Always Show Items",
		"Always show ground items", &Toggles["Always Show Items"],
		"Keeps ground item names on screen without having to hold the show items key.");
	Settings::AddToggle(GetName(), Settings::Section::ItemsDetails, "Always Show Item Stat Ranges",
		"Show item stat ranges", &Toggles["Always Show Item Stat Ranges"],
		"Shows the range each variable stat could have rolled.");
	Settings::AddToggle(GetName(), Settings::Section::ItemsDetails, "Suppress Invalid Stats", "Suppress invalid stats",
		&Toggles["Suppress Invalid Stats"],
		"Hides stat lines the game cannot describe rather than showing them raw.");

	Settings::AddToggle(GetName(), Settings::Section::ItemsGround, "Hide Redundant Scrolls", "Hide redundant scrolls",
		&Toggles["Hide Redundant Scrolls"],
		"Hides scrolls on the ground once you are carrying enough of them, or no tome to hold them.");
	Settings::AddNumber(GetName(), Settings::Section::ItemsGround, "Scroll Visibility Threshold", "Hidden scroll threshold",
		&scrollVisibilityThreshold, MAX_SCROLL_VISIBILITY_THRESHOLD,
		"How many scrolls you have to be carrying before the rest are hidden.",
		"Hide Redundant Scrolls");
	Settings::AddToggle(GetName(), Settings::Section::ItemsGround, "Hide Redundant Gold Piles",
		"Hide redundant gold piles", &Toggles["Hide Redundant Gold Piles"],
		"Hides gold when you cannot carry any more.");

	Settings::AddToggle(GetName(), Settings::Section::ItemsNotifications, "Item Drop Notifications", "Item drop notifications",
		&Toggles["Item Drop Notifications"], "Says in chat when an item drops.");
	Settings::AddToggle(GetName(), Settings::Section::ItemsNotifications, "Item Close Notifications", "Item close notifications",
		&Toggles["Item Close Notifications"], "Says in chat when an item is nearby.");
	Settings::AddToggle(GetName(), Settings::Section::ItemsNotifications, "Item Detailed Notifications",
		"Item detailed notifications", &Toggles["Item Detailed Notifications"],
		"Includes what is on the item rather than only its name.");
	Settings::AddToggle(GetName(), Settings::Section::ItemsNotifications, "Verbose Notifications", "Verbose notifications",
		&Toggles["Verbose Notifications"],
		"Says whether a notification was from an item dropping or coming into range.");

	Settings::AddKey(GetName(), Settings::Section::ItemsDetails, "Show Players Gear", "Show player's gear",
		&showPlayer, "Shows the gear of the player your cursor is over.");
}

void Item::OnUnload() {
	itemNamePatch->Remove();
	itemPropertiesPatch->Remove();
	itemPropertyStringDamagePatch->Remove();
	itemPropertyStringPatch->Remove();
	viewInvPatch1->Remove();
	viewInvPatch2->Remove();
	viewInvPatch3->Remove();
	permShowItems1->Remove();
	permShowItems2->Remove();
	permShowItems3->Remove();
	permShowItems4->Remove();
	permShowItems5->Remove();
	ItemDisplay::UninitializeItemRules();
}

void Item::OnLoop() {
	ForgetVerdictsIfWorldChanged();

	// A sound is made here, on the game loop, wherever it was asked for.
	// One of BH's own is played as loud as the game's own sound slider would
	// play one of the game's.
	unsigned int sound = ItemDisplay::TakeSoundDue(GetTickCount());
	if (sound != 0 && D2CLIENT_GetPlayerUnit()) {
		if (SoundPlayer::IsOwn(sound))
			SoundPlayer::Play(sound, (unsigned int)D2SOUND_GetSoundVolume());
		else
			D2CLIENT_PlaySound((int)sound);
	}

	if (!D2CLIENT_GetUIState(0x01))
		viewingUnit = NULL;

	if (viewingUnit && viewingUnit->dwUnitId) {
		if (!viewingUnit->pInventory){
			viewingUnit = NULL;
			D2CLIENT_SetUIVar(0x01, 1, 0);			
		} else if (!D2CLIENT_FindServerSideUnit(viewingUnit->dwUnitId, viewingUnit->dwType)) {
			viewingUnit = NULL;
			D2CLIENT_SetUIVar(0x01, 1, 0);
		}
	}
}

void Item::OnKey(bool up, BYTE key, LPARAM lParam, bool* block) {
	if (key == showPlayer) {
		*block = true;
		if (up)
			return;
		UnitAny* selectedUnit = D2CLIENT_GetSelectedUnit();
		if (selectedUnit && selectedUnit->dwMode != 0 && selectedUnit->dwMode != 17 && ( // Alive
					selectedUnit->dwType == 0 ||					// Player
					selectedUnit->dwTxtFileNo == 291 ||		// Iron Golem
					selectedUnit->dwTxtFileNo == 357 ||		// Valkerie
					selectedUnit->dwTxtFileNo == 418)) {	// Shadow Master
			viewingUnit = selectedUnit;
			if (!D2CLIENT_GetUIState(0x01))
				D2CLIENT_SetUIVar(0x01, 0, 0);
			return;
		}
	}
	for (map<string,Toggle>::iterator it = Toggles.begin(); it != Toggles.end(); it++) {
		if (key == (*it).second.toggle) {
			*block = true;
			if (up) {
				(*it).second.state = !(*it).second.state;
			}
			return;
		}
	}
}

void Item::OnLeftClick(bool up, unsigned int x, unsigned int y, bool* block) {
	if (up)
		return;
	if (D2CLIENT_GetUIState(0x01) && viewingUnit != NULL && x >= 400)
		*block = true;
}


void __fastcall Item::ItemNamePatch(wchar_t *name, UnitAny *item)
{
	// The hook is only installed while the display rules are on, but the state is
	// still what decides whether the rules have been read.
	if (!Toggles["Advanced Item Display"].state)
		return;

	char* szName = UnicodeToAnsi(name);
	string itemName = szName;

	LiveItem live(item);
	if (live.Known()) {
		GetItemName(&live.Unit(), itemName);
	} else {
		HandleUnknownItemCode(live.Unit().itemCode, "name");
	}

	// Some common color codes for text strings (see TextColor enum):
	// \xFF" "c; (purple)
	// \xFF" "c0 (white)
	// \xFF" "c1 (red)
	// \xFF" "c2 (green)
	// \xFF" "c3 (blue)
	// \xFF" "c4 (gold)
	// \xFF" "c5 (gray)
	// \xFF" "c6 (black)
	// \xFF" "c7 (tan)
	// \xFF" "c8 (orange)
	// \xFF" "c9 (yellow)

	/* Test code to display item codes */
	//string test3 = test_code;
	//itemName += " {" + test3 + "}";

	MultiByteToWideChar(CODE_PAGE, MB_PRECOMPOSED, itemName.c_str(), itemName.length(), name, itemName.length());
	name[itemName.length()] = 0;  // null-terminate the string since MultiByteToWideChar doesn't
	delete[] szName;
}

static ItemsTxt* GetArmorText(UnitAny* pItem) {
	ItemText* itemTxt = D2COMMON_GetItemText(pItem->dwTxtFileNo);
	int armorTxtRecords = *p_D2COMMON_ArmorTxtRecords;
	for (int i = 0; i < armorTxtRecords; i++) {
		ItemsTxt* armorTxt = &(*p_D2COMMON_ArmorTxt)[i];
		if (strcmp(armorTxt->szcode, itemTxt->szCode) == 0) {
			return armorTxt;
		}
	}
	return NULL;
}

void __stdcall Item::OnProperties(wchar_t * wTxt)
{
	const int MAXLEN = 1024;
	static wchar_t wDesc[128];// a buffer for converting the description
	UnitAny* pItem = *p_D2CLIENT_SelectedInvItem;
	if (!pItem || pItem->dwType != UNIT_ITEM)
		return;
	LiveItem live(pItem);
	if (!live.Known())
		return; // unknown item code
	UnitItemInfo &uInfo = live.Unit();

	// Add description
	if (Toggles["Advanced Item Display"].state) {
		NoteItemPointedAt(&uInfo);
		int aLen = wcslen(wTxt);
		string desc = GetItemDescription(&uInfo);
		if (desc != "") {
			auto chars_written = MultiByteToWideChar(CODE_PAGE, MB_PRECOMPOSED, desc.c_str(), -1, wDesc, 128);
			swprintf_s(wTxt + aLen, MAXLEN - aLen,
				L"%s%s\n",
				(chars_written > 0) ? wDesc : L"\377c1 Descirption string too long!",
				GetColorCode(TextColor::White).c_str());
		}
	}

	if (!(Toggles["Always Show Item Stat Ranges"].state ||
				GetKeyState(VK_CONTROL) & 0x8000) ||
			pItem == nullptr ||
			pItem->dwType != UNIT_ITEM) { /* skip armor range */ }
	else if (D2COMMON_IsMatchingType(pItem, ITEM_TYPE_ALLARMOR)) {
		//Any Armor ItemTypes.txt
		int aLen = 0;
		bool ebugged = false;
		bool spawned_with_ed = false;
		aLen = wcslen(wTxt);
		ItemsTxt* armorTxt = GetArmorText(pItem);
		DWORD base = D2COMMON_GetBaseStatSigned(pItem, STAT_DEFENSE, 0); // includes eth bonus if applicable
		DWORD min = armorTxt->dwminac; // min of non-eth base
		DWORD max_no_ed = armorTxt->dwmaxac; // max of non-eth base
		bool is_eth = pItem->pItemData->dwFlags & ITEM_ETHEREAL;
		if (((base == max_no_ed + 1) && !is_eth) || ((base == 3*(max_no_ed+1)/2) && is_eth)) { // means item spawned with ED
			spawned_with_ed = true;
		}
		if (is_eth) {
			min = (DWORD)(min * 1.50);
			max_no_ed = (DWORD)(max_no_ed * 1.50);
			if (base > max_no_ed && !spawned_with_ed) { // must be ebugged
				min = (DWORD)(min * 1.50);
				max_no_ed = (DWORD)(max_no_ed * 1.50);
				ebugged = true;
			}
		}

		// Items with enhanced def mod will spawn with base def as max +1.
		// Don't show range if item spawned with edef and hasn't been upgraded.
		if (!spawned_with_ed) {
			swprintf_s(wTxt + aLen, MAXLEN - aLen,
					L"%sBase Defense: %d %s[%d - %d]%s%s\n",
					GetColorCode(TextColor::White).c_str(),
					base,
					GetColorCode(statRangeColor).c_str(),
					min, max_no_ed,
					ebugged ? L"\377c5 Ebug" : L"",
					GetColorCode(TextColor::White).c_str()
					);
		}
	}

	int ilvl = pItem->pItemData->dwItemLevel;
	int alvl = GetAffixLevel(ilvl, (BYTE)uInfo.attrs->qualityLevel, uInfo.attrs->magicLevel);
	int quality = pItem->pItemData->dwQuality;
	// Add alvl
	if (Toggles["Advanced Item Display"].state
			&& ilvl != alvl
			&& (quality == ITEM_QUALITY_MAGIC || quality == ITEM_QUALITY_RARE || quality == ITEM_QUALITY_CRAFT)) {
		int aLen = wcslen(wTxt);
		swprintf_s(wTxt + aLen, MAXLEN - aLen,
				L"%sAffix Level: %d\n",
				GetColorCode(TextColor::White).c_str(),
				alvl);
	}

	// Add ilvl
	if (Toggles["Advanced Item Display"].state && ilvl > 1) {
		int aLen = wcslen(wTxt);
		swprintf_s(wTxt + aLen, MAXLEN - aLen,
				L"%sItem Level: %d\n",
				GetColorCode(TextColor::White).c_str(),
				ilvl);
	}
}

BOOL __stdcall Item::OnDamagePropertyBuild(UnitAny* pItem, DamageStats* pDmgStats, int nStat, wchar_t* wOut) {
	wchar_t newDesc[128];

	// Ignore a max stat, use just a min dmg prop to gen the property string
	if (nStat == STAT_MAXIMUMFIREDAMAGE || nStat == STAT_MAXIMUMCOLDDAMAGE || nStat == STAT_MAXIMUMLIGHTNINGDAMAGE|| nStat == STAT_MAXIMUMMAGICALDAMAGE ||
		nStat == STAT_MAXIMUMPOISONDAMAGE || nStat == STAT_POISONDAMAGELENGTH || nStat == STAT_ENHANCEDMAXIMUMDAMAGE)
		return TRUE;

	int stat_min, stat_max;
	wchar_t* szProp = nullptr;
	bool ranged = true;
	if (nStat == STAT_MINIMUMFIREDAMAGE) {
		if (pDmgStats->nFireDmgRange == 0)
			return FALSE;
		stat_min = pDmgStats->nMinFireDmg;
		stat_max = pDmgStats->nMaxFireDmg;
		if (stat_min >= stat_max) {
			szProp = D2LANG_GetLocaleText(D2STR_STRMODFIREDAMAGE);
			ranged = false;
		}
		else {
			szProp = D2LANG_GetLocaleText(D2STR_STRMODFIREDAMAGERANGE);
		}
	}
	else if (nStat == STAT_MINIMUMCOLDDAMAGE) {
		if (pDmgStats->nColdDmgRange == 0)
			return FALSE;
		stat_min = pDmgStats->nMinColdDmg;
		stat_max = pDmgStats->nMaxColdDmg;
		if (stat_min >= stat_max) {
			szProp = D2LANG_GetLocaleText(D2STR_STRMODCOLDDAMAGE);
			ranged = false;
		}
		else {
			szProp = D2LANG_GetLocaleText(D2STR_STRMODCOLDDAMAGERANGE);
		}
	}
	else if (nStat == STAT_MINIMUMLIGHTNINGDAMAGE) {
		if (pDmgStats->nLightDmgRange == 0)
			return FALSE;
		stat_min = pDmgStats->nMinLightDmg;
		stat_max = pDmgStats->nMaxLightDmg;
		if (stat_min >= stat_max) {
			szProp = D2LANG_GetLocaleText(D2STR_STRMODLIGHTNINGDAMAGE);
			ranged = false;
		}
		else {
			szProp = D2LANG_GetLocaleText(D2STR_STRMODLIGHTNINGDAMAGERANGE);
		}
	}
	else if (nStat == STAT_MINIMUMMAGICALDAMAGE) {
		if (pDmgStats->nMagicDmgRange == 0)
			return FALSE;
		stat_min = pDmgStats->nMinMagicDmg;
		stat_max = pDmgStats->nMaxMagicDmg;
		if (stat_min >= stat_max) {
			szProp = D2LANG_GetLocaleText(D2STR_STRMODMAGICDAMAGE);
			ranged = false;
		}
		else {
			szProp = D2LANG_GetLocaleText(D2STR_STRMODMAGICDAMAGERANGE);
		}
	}
	else if (nStat == STAT_MINIMUMPOISONDAMAGE) {
		if (pDmgStats->nPsnDmgRange == 0)
			return FALSE;
		if (pDmgStats->nPsnCount <= 0)
			pDmgStats->nPsnCount = 1;

		pDmgStats->nPsnLen = pDmgStats->nPsnLen / pDmgStats->nPsnCount;

		pDmgStats->nMinPsnDmg = stat_min = ((pDmgStats->nMinPsnDmg * pDmgStats->nPsnLen) + 128) / 256;
		pDmgStats->nMaxPsnDmg = stat_max = ((pDmgStats->nMaxPsnDmg * pDmgStats->nPsnLen) + 128) / 256;

		if (stat_min >= stat_max) {
			szProp = D2LANG_GetLocaleText(D2STR_STRMODPOISONDAMAGE);
			swprintf_s(newDesc, 128, szProp, stat_max, pDmgStats->nPsnLen / 25); // Per frame
		}
		else {
			szProp = D2LANG_GetLocaleText(D2STR_STRMODPOISONDAMAGERANGE);
			swprintf_s(newDesc, 128, szProp, stat_min, stat_max, pDmgStats->nPsnLen / 25);
		}
		wcscat_s(wOut, 1024, newDesc);
		return TRUE;
	}
	else if (nStat == STAT_SECONDARYMAXIMUMDAMAGE) {
		if (pDmgStats->dword14)
			return TRUE;
		return pDmgStats->nDmgRange != 0;
	}
	else if (nStat == STAT_MINIMUMDAMAGE || nStat == STAT_MAXIMUMDAMAGE || nStat == STAT_SECONDARYMINIMUMDAMAGE) {
		if (pDmgStats->dword14)
			return TRUE;
		if (!pDmgStats->nDmgRange)
			return FALSE;

		stat_min = pDmgStats->nMinDmg;
		stat_max = pDmgStats->nMaxDmg;

		if (stat_min >= stat_max) {
			return FALSE;
		}
		else {
			pDmgStats->dword14 = TRUE;
			szProp = D2LANG_GetLocaleText(D2STR_STRMODMINDAMAGERANGE);

		}
	}
	else if (nStat == STAT_ENHANCEDMINIMUMDAMAGE) {
		if (!pDmgStats->nDmgPercentRange)
			return FALSE;
		stat_min = pDmgStats->nMinDmgPercent;
		stat_max = (int) (D2LANG_GetLocaleText(10023)); // "Enhanced damage"
		szProp = L"+%d%% %s\n";
	}

	if (szProp == nullptr) {
		return FALSE;
	}

	if (ranged) {
		swprintf_s(newDesc, 128, szProp, stat_min, stat_max);
	}
	else {
		swprintf_s(newDesc, 128, szProp, stat_max);
	}

	// <!--
	if (newDesc[wcslen(newDesc) - 1] == L'\n')
		newDesc[wcslen(newDesc) - 1] = L'\0';
	if (newDesc[wcslen(newDesc) - 1] == L'\n')
		newDesc[wcslen(newDesc) - 1] = L'\0';

	OnPropertyBuild(newDesc, nStat, pItem, 0);
	// Beside this add-on the function is almost 1:1 copy of Blizzard's one -->
	wcscat_s(wOut, 1024, newDesc);
	wcscat_s(wOut, 1024, L"\n");

	return TRUE;
}

namespace {

// The flag on the stat lists holding an item's properties, as the tooltip asks
// for them.
const DWORD PropertyLists = 0x40;

TooltipStatRange::StatSource SourceOf(StatList* list) {
	TooltipStatRange::StatSource source;
	if (!list)
		return source;
	::Stat copied[256];
	DWORD count = D2COMMON_CopyStatList(list, copied, 256);
	source.reserve(count);
	for (DWORD i = 0; i < count; i++)
		source.push_back({ copied[i].wStatIndex, copied[i].wSubIndex, (int)copied[i].dwStatValue });
	return source;
}

// Every list the tooltip sums into a property line other than `rolledFrom`,
// found as D2Client finds them at 0x55B20.
std::vector<TooltipStatRange::StatSource> FixedSources(UnitAny* item, StatList* rolledFrom) {
	std::vector<StatList*> lists = {
		D2COMMON_GetStatList(item, 0, PropertyLists),
		D2COMMON_GetStatList(item, STATE_RUNEWORD, PropertyLists),
	};
	if (item->pInventory) {
		for (UnitAny* socketed = item->pInventory->pFirstItem; socketed;
				socketed = socketed->pItemData->pNextInvItem)
			lists.push_back(D2COMMON_GetStatList(socketed, 0, PropertyLists));
	}
	std::vector<TooltipStatRange::StatSource> fixed;
	for (StatList* list : lists) {
		if (list && list != rolledFrom)
			fixed.push_back(SourceOf(list));
	}
	return fixed;
}

// The range a unique, set item, runeword or superior quality record gives the
// stat, with any property raising it alongside (all resistances, say) added in.
bool RecordRange(ItemsTxtStat* stats, int count, int nStat, int nStatParam,
		TooltipStatRange::Range& range) {
	ItemsTxtStat* stat = GetItemsTxtStatByMod(stats, count, nStat, nStatParam);
	if (!stat)
		return false;
	range = { (int)stat->dwMin, (int)stat->dwMax };
	ItemsTxtStat* all = GetAllStatModifier(stats, count, nStat, nStatParam, stat);
	if (all) {
		range.low += all->dwMin;
		range.high += all->dwMax;
	}
	return true;
}

// The widest range any affix this item could have rolled gives the stat.
TooltipStatRange::Range AffixRange(UnitAny* pItem, int nStat, int nStatParam) {
	int nAffixes = *p_D2COMMON_AutoMagicTxt - D2COMMON_GetItemMagicalMods(1); // Number of affixes without Automagic
	int min = 0, max = 0;
	BnetData* pData = (*p_D2LAUNCH_BnData);
	int is_expansion = pData->nCharFlags & PLAYER_TYPE_EXPANSION;
	for (int i = 1;; ++i) {
		if (!pItem->pItemData->wAutoPrefix && i > nAffixes) // Don't include Automagic.txt affixes if item doesn't use them
			break;
		AutoMagicTxt* pTxt = D2COMMON_GetItemMagicalMods(i);
		if (!pTxt)
			break;
		bool is_classic_affix = pTxt->wVersion==1;
		bool is_expansion_affix = pTxt->wVersion!=0;
		// skip affixes that are not valid for expansion when using expansion stat ranges
		if (is_expansion && !is_expansion_affix) continue;
		// skip non-classic affixes when using classic stat ranges
		if (!is_expansion && !is_classic_affix) continue;
		//Skip if stat level is > 99
		if (pTxt->dwLevel > 99)
			continue;
		//Skip if stat is not spawnable
		if (pItem->pItemData->dwQuality < ITEM_QUALITY_CRAFT && !pTxt->wSpawnable)
			continue;
		//Skip for rares+
		if (pItem->pItemData->dwQuality >= ITEM_QUALITY_RARE  && !pTxt->nRare)
			continue;
		//Firstly check Itemtype
		bool found_itype = false;
		bool found_etype = false;

		for (int j = 0; j < 5; ++j)
		{
			if (!pTxt->wEType[j] || pTxt->wEType[j] == 0xFFFF)
				break;
			if (D2COMMON_IsMatchingType(pItem, pTxt->wEType[j])) {
				found_etype = true;
				break;
			}
		}
		if (found_etype) // next if excluded type
			continue;

		for (int j = 0; j < 7; ++j)
		{
			if (!pTxt->wIType[j] || pTxt->wIType[j] == 0xFFFF)
				break;
			if (D2COMMON_IsMatchingType(pItem, pTxt->wIType[j])) {
				found_itype = true;
				break;
			}
		}
		if (!found_itype)
			continue;

		ItemsTxtStat* stat = GetItemsTxtStatByMod(pTxt->hMods, 3, nStat, nStatParam);
		if (!stat)
			continue;
		min = min == 0 ? stat->dwMin : ((stat->dwMin < min) ? stat->dwMin : min);
		max = (stat->dwMax > max) ? stat->dwMax : max;
	}
	return { min, max };
}

}

void __stdcall Item::OnPropertyBuild(wchar_t* wOut, int nStat, UnitAny* pItem, int nStatParam) {
	if (!(Toggles["Always Show Item Stat Ranges"].state || GetKeyState(VK_CONTROL) & 0x8000) || pItem == nullptr || pItem->dwType != UNIT_ITEM) {
		return;
	}

	ItemData* data = pItem->pItemData;
	TooltipStatRange::Range rolled;
	bool found = false;
	StatList* rolledFrom = D2COMMON_GetStatList(pItem, 0, PropertyLists);
	if (data->dwFlags & ITEM_RUNEWORD) {
		RunesTxt* pTxt = GetRunewordTxtById(data->wPrefix[0]);
		found = pTxt && RecordRange(pTxt->hStats, 7, nStat, nStatParam, rolled);
		rolledFrom = D2COMMON_GetStatList(pItem, STATE_RUNEWORD, PropertyLists);
	}
	else if (data->dwQuality == ITEM_QUALITY_SET) {
		SetItemsTxt* pTxt = &(*p_D2COMMON_sgptDataTable)->pSetItemsTxt[data->dwFileIndex];
		found = RecordRange(pTxt->hStats, 9 + 10, nStat, nStatParam, rolled);
	}
	else if (data->dwQuality == ITEM_QUALITY_UNIQUE) {
		UniqueItemsTxt* pTxt = &(*p_D2COMMON_sgptDataTable)->pUniqueItemsTxt[data->dwFileIndex];
		found = RecordRange(pTxt->hStats, 12, nStat, nStatParam, rolled);
	}
	else if (data->dwQuality == ITEM_QUALITY_SUPERIOR) {
		QualityItemsTxt* pTxt = D2COMMON_GetQualityItemsTxt(data->dwFileIndex);
		found = pTxt && RecordRange(pTxt->hMods, 2, nStat, nStatParam, rolled);
	}
	else if (data->dwQuality == ITEM_QUALITY_MAGIC || data->dwQuality == ITEM_QUALITY_RARE || data->dwQuality == ITEM_QUALITY_CRAFT) {
		rolled = AffixRange(pItem, nStat, nStatParam);
		found = true;
	}
	if (!found || rolled.low >= rolled.high)
		return;

	TooltipStatRange::StatSource source = SourceOf(rolledFrom);
	if (!TooltipStatRange::Holds(source, nStat, nStatParam))
		return;
	TooltipStatRange::Range shown = TooltipStatRange::Shown(rolled,
		FixedSources(pItem, rolledFrom), nStat, nStatParam);
	if (nStat == STAT_LIFEPERLEVEL || nStat == STAT_MANAPERLEVEL || nStat == STAT_MAXENHANCEDDMGPERLEVEL || nStat == STAT_MAXDAMAGEPERLEVEL) {
		shown = TooltipStatRange::AtLevel(shown,
			D2COMMON_GetBaseStatSigned(D2CLIENT_GetPlayerUnit(), STAT_LEVEL, 0));
	}

	int aLen = wcslen(wOut);
	int leftSpace = 128 - aLen > 0 ? 128 - aLen : 0;
	if (leftSpace) {
		swprintf_s(wOut + aLen, leftSpace,
				L" %s[%d - %d]%s",
				GetColorCode(statRangeColor).c_str(),
				shown.low,
				shown.high,
				GetColorCode(TextColor::Blue).c_str());
	}
}

// Whether the property a table record names writes the stat with this param.
static bool SetsStat(PropertiesTxt* pProp, const ItemsTxtStat& record, int nStat, int nStatParam)
{
	for (int j = 0; j < 7; ++j) {
		if (pProp->wStat[j] == 0xFFFF) {
			break;
		}
		int param;
		if (pProp->wStat[j] == nStat &&
				TooltipStatRange::StatParam(pProp->nFunc[j], (int)record.dwPar, (short)pProp->wVal[j], param) &&
				param == nStatParam) {
			return true;
		}
	}
	return false;
}

/*
	Search mod used in MagicPrefix.txt, UniqueItemsTxt, RunesTxt, etc. (index from Properties.txt) by ItemStatCost.txt stat index
	@param nStatParam - param column for property (skill id etc)
	@param nStat - ItemStatCost.txt record id
	@param nStats - number of pStats
	@param pStats - pointer to ItemsTxtStat* array [PropertiesTxt Id, min, max val)
*/
ItemsTxtStat* GetItemsTxtStatByMod(ItemsTxtStat* pStats, int nStats, int nStat, int nStatParam)
{
	if (nStat == STAT_SKILLONKILL || nStat == STAT_SKILLONHIT || nStat == STAT_SKILLONSTRIKING || nStat == STAT_SKILLONDEATH ||
		nStat == STAT_SKILLONLEVELUP || nStat == STAT_SKILLWHENSTRUCK || nStat == STAT_CHARGED ||
		nStat == STAT_MINIMUMCOLDDAMAGE || nStat == STAT_MINIMUMLIGHTNINGDAMAGE || nStat == STAT_MINIMUMFIREDAMAGE || nStat == STAT_MINIMUMPOISONDAMAGE || nStat == STAT_MINIMUMMAGICALDAMAGE) // Skip skills without ranges
	{
		return nullptr;
	}
	for (int i = 0; i<nStats; ++i) {
		if (pStats[i].dwProp == 0xffffffff) {
			break;
		}
		PropertiesTxt * pProp = &(*p_D2COMMON_sgptDataTable)->pPropertiesTxt[pStats[i].dwProp];
		if (pProp == nullptr) {
			break;
		}
		if (pProp->wStat[0] == 0xFFFF && pProp->nFunc[0] == 7 && (nStat == STAT_ENHANCEDDAMAGE || nStat == STAT_ENHANCEDMINIMUMDAMAGE || nStat == STAT_ENHANCEDMAXIMUMDAMAGE ||
			nStat == STAT_MAXENHANCEDDMGPERTIME || nStat == STAT_MAXENHANCEDDMGPERLEVEL)) {
			return &pStats[i];
		}
		else if (pProp->wStat[0] == 0xFFFF && pProp->nFunc[0] == 6 && (nStat == STAT_MAXIMUMDAMAGE || nStat == STAT_SECONDARYMAXIMUMDAMAGE ||
			nStat == STAT_MAXDAMAGEPERTIME || nStat == STAT_MAXDAMAGEPERLEVEL)) {
			return &pStats[i];
		}
		else if (pProp->wStat[0] == 0xFFFF && pProp->nFunc[0] == 5 && (nStat == STAT_MINIMUMDAMAGE || nStat == STAT_SECONDARYMINIMUMDAMAGE)) {
			return &pStats[i];
		}
		if (SetsStat(pProp, pStats[i], nStat, nStatParam)) {
			return &pStats[i];
		}
	}
	return nullptr;
}

/*
	Find other mod that inflates the original
	@param pOrigin  - original stat
	@param nStat - ItemStatCost.txt record id
	@param nStatParam - param of the stat (skill id etc)
	@param nStats - number of pStats
	@param pStats - pointer to ItemsTxtStat* array [PropertiesTxt Id, min, max val)
*/
ItemsTxtStat* GetAllStatModifier(ItemsTxtStat* pStats, int nStats, int nStat, int nStatParam, ItemsTxtStat* pOrigin)
{
	for (int i = 0; i<nStats; ++i) {
		if (pStats[i].dwProp == 0xffffffff)
			break;
		if (&pStats[i] == pOrigin)
			continue;

		PropertiesTxt * pProp = &(*p_D2COMMON_sgptDataTable)->pPropertiesTxt[pStats[i].dwProp];
		if (pProp == nullptr) {
			break;
		}

		if (SetsStat(pProp, pStats[i], nStat, nStatParam)) {
			return &pStats[i];
		}
	}
	return nullptr;
}

RunesTxt* GetRunewordTxtById(int rwId)
{
	int n = *(D2COMMON_GetRunesTxtRecords());
	for (int i = 1; i < n; ++i)
	{
		RunesTxt* pTxt = D2COMMON_GetRunesTxt(i);
		if (!pTxt)
			break;
		if (pTxt->dwRwId == rwId)
			return pTxt;
	}
	return 0;
}

UnitAny* Item::GetViewUnit ()
{
	UnitAny* view = (viewingUnit) ? viewingUnit : D2CLIENT_GetPlayerUnit();
	if (view->dwUnitId == D2CLIENT_GetPlayerUnit()->dwUnitId)
		return D2CLIENT_GetPlayerUnit();

	Drawing::Texthook::Draw(*p_D2CLIENT_PanelOffsetX + 160 + 320, 300, Drawing::Center, 0, White, "%s", viewingUnit->pPlayerData->szName);
	return viewingUnit;
}

void __declspec(naked) ItemName_Interception()
{
	__asm {
		mov ecx, edi
		mov edx, ebx
		call Item::ItemNamePatch
		mov al, [ebp+0x12a]
		ret
	}
}


__declspec(naked) void __fastcall GetProperties_Interception()
{
	__asm
	{
		push eax
		call Item::OnProperties
		add esp, 0x808
		ret 12
	}
}

/*	Wrapper over D2CLIENT.0x2E04B (1.13d)
	BOOL __userpurge ITEMS_BuildDamagePropertyDesc@<eax>(DamageStats *pStats@<eax>, int nStat, wchar_t *wOut)
	Function is pretty simple so I decided to rewrite it.
	@esp-0x20:	pItem
*/
void __declspec(naked) GetItemPropertyStringDamage_Interception()
{
	__asm {
		push[esp + 8]			// wOut
		push[esp + 8]			// nStat
		push eax				// pStats
		push[esp - 0x20 + 12]	// pItem

		call Item::OnDamagePropertyBuild

		ret 8
	}
}

/* Wrapper over D2CLIENT.0x2E06D (1.13d)
	As far I know this: int __userpurge ITEMS_ParseStats_6FADCE40<eax>(signed __int32 nStat<eax>, wchar_t *wOut<esi>, UnitAny *pItem, StatListEx *pStatList, DWORD nStatParam, DWORD nStatValue, int a7)
	Warning: wOut is 128 words length only!
	@ebx the nStat value
	@edi pStatListEx
	@esp-0x10 seems to always keep pItem *careful*
*/
void __declspec(naked) GetItemPropertyString_Interception()
{
	static DWORD rtn = 0; // if something is stupid but works then it's not stupid!
	__asm
	{
		pop rtn
		// Firstly generate string using old function
		call D2CLIENT_ParseStats_J
		push rtn

		push [esp - 4] // preserve nStatParam

		push eax // Store result
		mov eax, [esp - 0x10 + 8 + 4] // pItem
		push ecx
		push edx

		// Then pass the output to our func
		push [esp + 12] // nStatParam
		push eax // pItem
		push ebx // nStat
		push esi // wOut

		call Item::OnPropertyBuild

		pop edx
		pop ecx
		pop eax

		add esp, 4 // clean nStatParam

		ret
	}
}

void __declspec(naked) ViewInventoryPatch1_ASM()
{
	__asm {
		push eax;
		call Item::GetViewUnit;
		mov esi, eax;
		pop eax;
		ret;
	}
}
void __declspec(naked) ViewInventoryPatch2_ASM()
{
	__asm {
		push eax;
		call Item::GetViewUnit;
		mov ebx, eax;
		pop eax;
		ret;
	}
}
void __declspec(naked) ViewInventoryPatch3_ASM()
{
	__asm
	{
		push eax;
		push ebx;
		call Item::GetViewUnit;

		mov ebx, [edi];
		cmp ebx, 1;
		je OldCode;

		mov edi, eax;

		OldCode:
		pop ebx;
		pop eax;
		test eax, eax;
		mov ecx, dword ptr [edi + 0x60];

		ret;
	}
}

//seems to force alt to be down
BOOL Item::PermShowItemsPatch1()
{
	return Toggles["Always Show Items"].state || D2CLIENT_GetUIState(UI_GROUND_ITEMS);
}

//these two seem to deal w/ fixing the inv/waypoints when alt is down
//one of them breaks being able to not hover monsters when holding alt
//e.g. if ur wwing as a barb and dont want to lock a monster u usually hold
//alt (or space or whatever u have show items bound to). this is broken with
//these patches.
BOOL Item::PermShowItemsPatch2() {
	return Toggles["Always Show Items"].state || D2CLIENT_GetUIState(UI_GROUND_ITEMS);
}

BOOL Item::PermShowItemsPatch3() {
	return Toggles["Always Show Items"].state || D2CLIENT_GetUIState(UI_GROUND_ITEMS);
}


void __declspec(naked) PermShowItemsPatch1_ASM()
{
	__asm {
		call Item::PermShowItemsPatch1
		test eax, eax
		ret
	}
}


void __declspec(naked) PermShowItemsPatch2_ASM()
{
	__asm {
		call Item::PermShowItemsPatch2
		test eax, eax
		je orgcode
		ret
		orgcode :
		mov eax, dword ptr[esp + 0x20]
			test eax, eax
			ret
	}
}


void __declspec(naked) PermShowItemsPatch3_ASM()
{
	__asm {
		push ebp
		push esi
		call Item::PermShowItemsPatch3
		test eax, eax
		pop esi
		pop ebp
		jz 	outcode
		cmp ebp, 0x20
		jge outcode
		ret
		outcode :
		add dword ptr[esp], 0x38A  //to 6FB0DD89
			ret
	}
}


void __declspec(naked) PermShowItemsPatch4_ASM()
{
	__asm {
		push eax
		call Item::PermShowItemsPatch1
		mov ecx, eax
		pop eax
		ret
	}
}
