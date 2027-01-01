# A save is judged by what it newly hides

Before the Forge's item rules are saved, a set of made up items is put to the filter in force and to the filter as it has been edited. What is shown by the first and hidden by the second is what the save would lose, and a save that loses something prized, or a great deal, is asked about first. The rule being written is not judged at all, only what the whole filter comes to.

## Why

The Forge's rules are tried before the filter file's, so a short rule goes a long way. `NMAG` hides every rune, and `MAG` hides the charms and jewels the file would have shown. Neither looks wrong as it is written.

What a rule hides cannot be read off the rule. It depends on the rules above it, on the file under it and on the filter level. Items also go missing with no hiding rule touched: where a rule that shows them is deleted, switched off, narrowed or moved down, or a filter is imported. Comparing the two filters catches all of these in the one place.

## Asked about once

Only what is shown now can be lost. A player who means to hide a unique says so once: from then on the filter in force hides it, and no later save loses it again. A warning about what the filter hides, however it came to, would be put up at every save, and would soon be answered without being read.

## What is prized

Counting items does not work by itself. Against the shipped filter a rule that hides ordinary rare gear takes a quarter of everything shown, and one that hides every rune takes a fiftieth. So losing any one of some kinds is enough: runes from Lem up, the uniques and sets the Simulator lists as the best, every unique whose base is of treasure class 87, charms, jewels, rings, amulets, keys, organs, essences and tokens. For the rest it takes three quarters of the uniques or of the set items, or over half of everything.

Treasure class 87 is worked out from the game's tables, from the level of a unique's base, so that no list of names has to be kept.

## Considered options

Warning about a rule with few conditions is simple, and wrong both ways: `RUNE>0` is one condition and `ETH NMAG SOCK=0` is three.

A setting that turns the warning off was left out. It is met only by a save that newly hides something prized, and one click answers it.

## Consequences

The items are judged at the filter level set, as a character of level 90 in Hell finds them. A rule for another level, or for early characters, is not checked. Nor is a filter changed by hand and read again with `.reload`.

Judging takes about 70 milliseconds with a filter of 3,287 rules, so it is done as a save is asked for, and for the rule in hand once it has been left alone for a moment.
