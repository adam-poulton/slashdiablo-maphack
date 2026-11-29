#pragma once
#include "../../Constants.h"
#include "../../D2Ptrs.h"
#include "../../Config.h"
#include "../../MPQInit.h"
#include "../../BH.h"
#include <cstdlib>
#include <regex>
#include "ItemFacts.h"

#include "ItemFilter.h"
#include "ItemForge.h"
#include "ItemForgeShared.h"

extern std::map<std::string, int> UnknownItemCodes;

extern vector<Rule*> RuleList;
extern vector<Rule*> NameRuleList;
extern vector<Rule*> DescRuleList;
extern vector<Rule*> MapRuleList;
extern vector<Rule*> DoNotBlockRuleList;
extern vector<Rule*> IgnoreRuleList;
extern vector<pair<string, string>> rules;

extern map<string, string> condition_group;

namespace ItemDisplay {
	void InitializeItemRules();
	void UninitializeItemRules();
	bool UntestedSettingsUsed();

	// The filter the Forge edits, which is put to an item ahead of the rules
	// above, and whether it is put to items at all.
	ItemForge::Shared& ForgeFilter();
	bool& ForgeEnabled();

	// What stops parts of the Forge's filter being used, as the filter was when
	// items were last judged by it.
	std::vector<ItemForge::Problem> ForgeProblems();

	// What a condition is read against, for whoever reads one outside the rules:
	// the skills a player has said are worth counting, and what the tables hold.
	const ItemFilterSettings& FilterSettings();
}

/*
 * What both filters make of one item, whichever way it reached them.
 *
 * The Forge's rules are asked first. An item one of them claims is that rule's
 * and the rules of the filter source are not asked about it at all; any other
 * item is theirs, exactly as it would be with no Forge. forge is given what the
 * Forge decided, which says whether it claimed the item.
 */
RuleMatch MatchItem(const ItemFacts &facts, const FilterContext &context,
		unsigned int pingLevel, ItemForge::Verdict *forge = NULL);
void HandleUnknownItemCode(char *code, char *tag);

/*
 * What the rules make of an item in the world.
 *
 * Each is worked out once for an item and kept until the item changes. They are
 * three questions rather than one because they are wanted in different places
 * and at different rates: every item on the ground is named on every frame,
 * every item in every room is asked about the automap on every frame, and a
 * description is wanted only for the one item being looked at.
 *
 * The map actions come back as a copy of a short list of pointers rather than
 * as a reference into what is kept, because naming an item goes back through
 * the game and returns here, and what is kept may have moved by then.
 */
void GetItemName(UnitItemInfo *uInfo, string &name);
std::string GetItemDescription(UnitItemInfo *uInfo);
std::vector<const Action*> GetItemMapActions(UnitItemInfo *uInfo);

// Everything the rules decided about the item, under the filter level in force:
// whether it is shown or hidden, and the colour a notification about it is in.
RuleMatch GetItemMatch(UnitItemInfo *uInfo);

// Forgets what was worked out about every item, for when the rules or the
// settings they were worked out under have changed.
void ResetItemVerdicts();

// The same, for the parts of the world a rule reads that change while a game is
// being played: how far the character has got and where they are standing.
void ForgetVerdictsIfWorldChanged();

// Counts the times what was worked out has been forgotten, by either of the
// two above. Something keeping answers of its own about items can tell from it
// that they were reached under rules or a world that are no longer in force.
unsigned int ItemVerdictsGeneration();
void SubstituteNameVariables(UnitItemInfo *uInfo, string &name, const string &action_name);
BYTE GetRequiredLevel(UnitAny* item);
