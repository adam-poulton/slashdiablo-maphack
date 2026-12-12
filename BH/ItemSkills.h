#pragma once

// Skills the player's items give through stats rather than charges, which the
// player's skill list holds as entries of their own. Two stats give one:
// an oskill (stat 97, item_nonclassskill), to a player of any class, and
// "+N to a skill" (stat 107, item_singleskill), only to a player of the skill's
// class. The other stat can still give a skill when one of them falls to nothing,
// as Enigma's Teleport does once an orb with +1 to Teleport comes off.
namespace ItemSkills {

enum class Grant { Oskill, ClassSkill };

// Whether the player keeps such a skill when one of the two stats falls to
// nothing for it: they have points in it, or the other stat still gives it.
// otherLevel is the other stat's value for the skill.
bool Kept(Grant lost, int points, int otherLevel, bool skillOfPlayersClass);

}
