#include "GameRoom.h"
#include "WornPair.h"
#include "../../Constants.h"
#include "../../D2DataTables.h"
#include "../../D2Ptrs.h"

namespace GameRoom {

// Rows of ItemTypes.txt.
enum {
	TYPE_GOLD = 4,
	TYPE_BOW_QUIVER = 5,
	TYPE_CROSSBOW_QUIVER = 6,
	TYPE_RING = 10,
	TYPE_BOOK = 18,
	TYPE_SCROLL = 22,
	TYPE_BOW = 27,
	TYPE_CROSSBOW = 35,
	TYPE_MISSILE_POTION = 38,
	TYPE_WEAPON = 45,
	TYPE_ANY_SHIELD = 51,
	TYPE_HAND_TO_HAND = 67
};

static const ItemsTxt* BaseOf(UnitAny* item) {
	return (const ItemsTxt*)D2COMMON_GetItemText(item->dwTxtFileNo);
}

static const ItemTypesTxt* TypeOf(UnitAny* item) {
	const sgptDataTable* tables = *p_D2COMMON_sgptDataTable;
	int type = D2COMMON_GetItemType(item);
	if (type < 0 || type >= (int)tables->dwItemsTypeRecs)
		return NULL;
	return &tables->pItemsTypeTxt[type];
}

static bool IsCube(UnitAny* item) {
	const ItemsTxt* base = BaseOf(item);
	return base && strncmp(base->szcode, "box", 3) == 0;
}

static bool FitsIn(UnitAny* player, UnitAny* item, BYTE storage, int* column, int* row) {
	int layout = D2COMMON_GetInventoryLayoutId(player, storage, *p_D2CLIENT_ExpCharFlag);
	return D2COMMON_GetFreePosition(player->pInventory, item, layout, column, row, storage) != 0;
}

static bool GoesOnStack(UnitAny* player, UnitAny* item, const ItemTypesTxt* type) {
	Inventory* inventory = player->pInventory;
	if (D2COMMON_IsMatchingType(item, TYPE_SCROLL) || D2COMMON_IsMatchingType(item, TYPE_BOOK))
		return D2COMMON_FindFillableBook(inventory, item, NULL) != NULL;

	if (!BaseOf(item)->bstackable || !type->bAutoStack)
		return false;
	return (type->wQuiver && D2COMMON_FindFillableEquipped(inventory, item, NULL)) ||
		D2COMMON_FindFillableStack(inventory, item, NULL);
}

static bool GoesInBelt(UnitAny* player, UnitAny* item, const ItemTypesTxt* type) {
	int slot;
	return type->bBeltable &&
		D2COMMON_BelongsInBelt(player->pInventory, item) &&
		D2COMMON_GetFreeBeltSlot(player->pInventory, item, &slot);
}

static WornPair::Item WornItem(UnitAny* player, UnitAny* item) {
	WornPair::Item worn;
	worn.bow = D2COMMON_IsMatchingType(item, TYPE_BOW) != 0;
	worn.crossbow = D2COMMON_IsMatchingType(item, TYPE_CROSSBOW) != 0;
	worn.bowQuiver = D2COMMON_IsMatchingType(item, TYPE_BOW_QUIVER) != 0;
	worn.crossbowQuiver = D2COMMON_IsMatchingType(item, TYPE_CROSSBOW_QUIVER) != 0;
	worn.shield = D2COMMON_IsMatchingType(item, TYPE_ANY_SHIELD) != 0;
	worn.weapon = D2COMMON_IsMatchingType(item, TYPE_WEAPON) != 0;
	worn.twoHanded = BaseOf(item)->b2handed != 0;
	worn.dualWielded = player->dwTxtFileNo == CLASS_BAR ||
		(player->dwTxtFileNo == CLASS_ASN && D2COMMON_IsMatchingType(item, TYPE_HAND_TO_HAND));
	worn.ring = D2COMMON_IsMatchingType(item, TYPE_RING) != 0;
	return worn;
}

static bool ShootsIt(UnitAny* weapon, UnitAny* quiver) {
	const ItemTypesTxt* type = weapon ? TypeOf(weapon) : NULL;
	return type && D2COMMON_IsMatchingType(quiver, type->wShoots);
}

// D2Game 1.13c, 0xD2610.
static bool GoesOnCharacter(UnitAny* player, UnitAny* item, const ItemTypesTxt* type) {
	DWORD flags = item->pItemData->dwFlags;
	if (!type->bBody || (!type->bBodyLoc1 && !type->bBodyLoc2) ||
			!(flags & ITEM_IDENTIFIED) || (flags & (ITEM_BROKEN | ITEM_NOEQUIP)) ||
			D2COMMON_GetItemType(item) == TYPE_MISSILE_POTION ||
			!D2COMMON_MeetsRequirements(item, player, 0, NULL, NULL, NULL))
		return false;

	Inventory* inventory = player->pInventory;
	if (type->wQuiver &&
			!ShootsIt(D2COMMON_GetEquippedItem(inventory, EQUIP_RIGHT_PRIMARY), item) &&
			!ShootsIt(D2COMMON_GetEquippedItem(inventory, EQUIP_LEFT_PRIMARY), item))
		return false;

	UnitAny* first = D2COMMON_GetEquippedItem(inventory, type->bBodyLoc1);
	UnitAny* second = D2COMMON_GetEquippedItem(inventory, type->bBodyLoc2);
	if (type->bBodyLoc1 == type->bBodyLoc2)
		return !first;
	if (first && second)
		return false;
	if (!first && !second)
		return true;
	return WornPair::GoTogether(WornItem(player, item), WornItem(player, first ? first : second));
}

bool Takes(UnitAny* player, UnitAny* item) {
	const ItemTypesTxt* type = TypeOf(item);
	int column, row;
	return !type ||
		D2COMMON_GetItemType(item) == TYPE_GOLD ||
		FitsIn(player, item, STORAGE_INVENTORY, &column, &row) ||
		GoesOnStack(player, item, type) ||
		GoesOnCharacter(player, item, type) ||
		GoesInBelt(player, item, type);
}

static bool CarriesCube(UnitAny* player) {
	for (UnitAny* item = player->pInventory->pFirstItem; item; item = item->pItemData->pNextInvItem) {
		if (!item->pItemData)
			return false;
		if (item->dwMode == ITEM_MODE_INV_STASH_CUBE_STORE &&
				item->pItemData->ItemLocation == STORAGE_INVENTORY && IsCube(item))
			return true;
	}
	return false;
}

// The server checks neither of the first two. It would put the cube into itself,
// which leaves the character without one and unable to pick up another, and an
// item into the cube of a character who does not carry one.
bool InCube(UnitAny* player, UnitAny* item, int* column, int* row) {
	return !IsCube(item) && CarriesCube(player) &&
		FitsIn(player, item, STORAGE_CUBE, column, row);
}

}
