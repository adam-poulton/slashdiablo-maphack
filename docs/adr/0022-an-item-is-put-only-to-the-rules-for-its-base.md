# An item is put only to the rules for its base

A rule is asked, as it is read, which bases it could match an item of, and an item is put only to the rules that could match one of its own. What is settled ahead of time is what an item's code and its row of the game's tables settle by themselves; everything else about a rule is left to be judged when there is an item. This goes for the rules of the filter file, whose five sub-lists (ADR 0003) are kept, one set for each base, and for the Forge's rules and name parts.

## Why

An item that is shown is judged as its packet arrives, again as a unit, and a third time to be named. Against the shipped filter that was about half a millisecond an item. 40 drops landing in one frame took BH 14 to 16 ms, and the frame ran as much over. Losing every verdict at once, as a level-up or a change of area does, took 25 to 30 ms with 65 items on the ground.

Most rules name the items they are for, so most of each walk was spent finding out that an amulet is not a helm. On the recorded drops an item now meets some 27 rules in each list, where the name list alone is 1,843 long.

The Forge starts with few rules, but it can import a filter file whole, and its rules are tried before the file's. The shipped filter brought into it is 3,047 rules, and an item no rule claims is put to every one.

## In two steps

The bases a rule could match are worked out as it is read. The rules for one base are gathered as the first item of it turns up, which takes a pass over a set of bits for each rule: about a hundredth of a millisecond for the shipped filter.

Doing both as the first item of a base turns up was tried, and made the first large drop slower than walking everything: a burst brings many bases at once, which is when there is no time to spare. Doing both as the rules are read gathers lists for hundreds of bases that never drop, and the Forge reads its rules again with every edit.

Gathering changes the index as an item is judged, so items are judged on one thread. They already were: the game handles the packets it receives on the thread it draws with.

## Considered options

Filing by quality, ethereality, difficulty and filter level as well leaves about three rules in each list rather than 27. The walk is by then too short for that to be seen in a frame, and it multiplies the sets of lists by every combination of what they are filed by, several of which change during a game.

Reusing the verdict reached about the packet for the unit it becomes would save one of the three walks. ADR 0002 has why the two can differ, and with the walks this short there is little left to save.

## Consequences

A rule left out of a list is one that could not have matched, so which rule decides an item is unchanged. `FilterReplayTests` puts every recorded drop to the shipped filter both ways, as it stands and imported into the Forge, and holds the two to the same answer.

A condition written later is safe without being told about any of this: unless it says what a base settles about it, it is taken to be possible for every base. One that reads only an item's code and row should derive from `BaseCondition`, or the rules using it are put to everything.

Reading a filter takes a few milliseconds longer. An item whose row is not one the index was made from is put to every rule.
