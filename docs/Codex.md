Codex
=====

An in-game reference window. It is a tabbed panel, so lookups that would
otherwise mean alt-tabbing to a wiki can live in the game. It has eight tabs,
**Runewords**, **Uniques**, **Sets**, **Recipes**, **Bases**, **Affixes**,
**Monsters** and **Areas**. Click a tab to switch to it, `Tab` / `Shift + Tab` to cycle or use the
chat commands.

## Opening it

`Codex: True, VK_NUMPAD9` in `BH_settings.cfg` enables the window and sets
the hotkey. Defaults are on and numpad 9. The hotkey is also bindable from the
settings window, under **Codex** on the Codex and Forge page.

* Press the hotkey to open the window, and again to close it.
* **Escape closes it** while it is open, instead of opening the game menu.
* Right-clicking the title bar also closes it.
* Drag the open window by its title bar. The position is remembered in `UI.ini`.
* It is in the menu of the `Tools` button, with BH's other tools. Ctrl-click the
  button to open the menu, and click `Codex`.
* `.codex` in chat opens it on whichever tab was last in front.

Closing the window clears where you had got to, so it opens on a clean list
rather than on the last thing you searched for. That includes any conditions you
had set.

## Reading the tables

The Runewords, Uniques, Sets, Recipes and Bases tabs are tables, with the
description of the row in hand beside them.

* Click a heading in gold to sort by that column, again to sort it the other
  way, and a third time to put the rows back as they were. `Level` is the
  character level the item asks for.
* Click a row to select it, and again to let go of it. The up and down arrows,
  `Page Up`, `Page Down`, `Home` and `End` move the selection.
* On the Sets, Recipes and Bases tabs, and on the Uniques tab once they are
  grouped, the rows are under headings that start folded, each with a count of
  what is under it. Click anywhere along a heading to open or shut it. Sorting
  orders the rows under each heading and leaves the headings where they are.
* Searching holds every heading open, and what you had folded is folded again
  once the search is emptied.
* A name too long for its column goes on to a second line. Widen the window to
  give the columns more room.

## Pictures

On the Uniques, Sets and Bases tabs the description has a picture of the item
over it, as the game draws it in your inventory. A unique or a set item has the
artwork and the colour of its own the game gives it. The game has several
pictures of a ring, an amulet, a jewel and a charm and picks one for each it
drops, and the first of them is shown. Runewords and recipes are made on a range
of things and have none.

In a wide window the picture is in the pane beside the list and scrolls with the
description. In a narrower one, where the description floats beside the window,
the picture is left out when the two together would be taller than the screen.

A picture is read from your game's archives the first time you point at
something that shows it.

To have the descriptions without pictures, untick **Show item images**, under
**Codex** on the Codex and Forge page of the settings window, or set it in
`BH_settings.cfg`:

```
Codex Item Images: False
```

A monster has a picture too, with a setting of its own: see the
[Monsters tab](#monsters-tab).

## Searching by what something grants

Searching matches words. To ask what something *grants* - every unique that can
roll thirty faster cast rate, say - use the filter button on the right of the
search box.

Clicking it drops a row of conditions under the search box. A condition is a
stat, a comparison and a number, and the **+ Condition** line under the last
row adds another. Conditions are combined with the search and with each other,
so every one of them has to be satisfied: `Faster Cast Rate > 20` and
`Fire Resist > 30` finds what rolls both, not either.

* The stat box is a search of its own. Type into it and pick from the list that
  drops below. The names are the game's own words for each stat; where two would
  otherwise read alike the one measured as a percentage says so, so flat Cold
  Absorb and `Cold Absorb %` are separate entries.
* Only the stats something in the tab actually grants are offered, so a
  condition can always be satisfied by something. Which stats those are changes
  with the tab.
* **Leave the number empty** and the condition matches anything granting that
  stat at all, whatever it rolls. That is the quickest way to ask what has
  Crushing Blow, or what can spawn with sockets.
* `>` and `<` are the wording the item filter uses, and mean the same: `>` is
  more than, and it is answered on the best roll. `= 30` finds anything that can
  roll exactly thirty, which for a range means thirty falls inside it.
* A condition does nothing until it names a stat, so adding a row does not empty
  the list while you are still filling it in.
* The `x` at the end of a row takes it away, and empties it when it is the only
  row left - which is how you call off the filter without closing the window.

Conditions are shared between the Runewords, Uniques and Sets tabs, as the
search box is, so you can ask the same question of each in turn. The other tabs
do not offer them and the button is not drawn there.

Clicking the button again puts the rows away **but leaves them applied**, which
is how you get the room back on a small window without losing the query. The
button's funnel turns gold whenever something is being filtered on, and the
footer says how many conditions are in force.

There are things a condition cannot find, all of them deliberate and all of them
listed in `docs/adr/0005`: amounts granted per character level, poison damage,
and a handful of properties the tables give no stat to. A search for life does
not find Harlequin Crest, whose life is granted per level.

## Starting a Forge rule from an item

On the Uniques, Sets and Bases tabs, the selected item can be the start of an
item rule in the Forge. Click the **+** at the end of its row, or **+ Forge rule**
under its description where the window is wide enough to show one beside the
list. The Forge opens in front on its rules, with the new rule picked, and the
Codex stays open behind it. `Discard` in the Forge's footer takes it out again
and `Confirm` keeps it. Like any change in the Forge, it names items on the
ground, and is written to its file, once you click `Save changes`. Until then the
Forge's `Tester` shows what it makes of an item.

* The rule asks for the item's base, and for a unique or a set piece its quality
  as well. It asks for no stats: the game does not say what an item rolled until
  it is identified, so a rule that did would miss it on the ground.
* Uniques that share a base cannot be told apart until they are identified, so a
  rule started from Nagelring matches every unique ring. It is named
  `Unique Ring` to say so, where Harlequin Crest's takes its name. Set pieces
  that share a base are the same.
* A rule from the Bases tab matches the base in any quality.
* The rule is **off** until you switch it on, and goes first in the group you last
  had in hand, ahead of any wider rule there. The first rule an item matches
  decides about it.

## Runewords tab

Every runeword recipe the game allows, read from your `Runes.txt` and
`ItemTypes.txt` in the game MPQ archives when BH starts. `Runes.txt` also carries
dozens of placeholder rows that were never finished; those are skipped, leaving
the 78 released runewords plus the realm's server-side `Plague`.

`.rw <search>` opens the tab with that search already applied; `.runewords` is a
longer alias. Matches are shown in the window only, not repeated into the chat
log.

Searching matches the runeword's name, its rune names and the item types it is
allowed in, so `ber` finds every runeword that takes a Ber rune and `polearm`
every one that can be made in a polearm.
The number of runes in a recipe is the number of sockets the base needs.

### Summary panel

Point at a recipe and it is described beside the window: its runes, the character
level it requires - which is the highest requirement among its runes - the bases
it can go in, and its stats.

The stats are read from the same tables and string files the game itself uses to
describe an item, so the wording matches the finished item in whatever language
your client is installed in.

## Uniques tab

Every unique item the game allows, with what it rolls, read from your
`UniqueItems.txt` in the game MPQ archives when BH starts. The file carries
unreleased and placeholder rows alongside the real ones; only the rows it flags
as enabled are listed.

`.uni <search>` opens the tab with that search already applied; `.uniques` is a
longer alias.

Searching matches the unique's name, its base item and the base's item type, so
`amulet` finds every unique amulet and `diadem` only Griffon's Eye.

The columns are the unique's name, its base and the level it requires. **Group
by base type**, over the table, gathers the uniques under the kind of item each
is - `Polearm`, `Armor`, `Ring` - in the order the Bases tab has them, with
the uniques of a kind in order of name. It stays as you leave it until the game
is closed, and starts unticked.

### Summary panel

Point at a unique and it is described beside the window: its base item, the
character level it requires, and its stats, rendered exactly as they are on
[the Runewords tab](#summary-panel) - added together, ordered by `descpriority`
and grouped by `dgrp`, since every tab renders stats through the same code.


## Sets tab

Every piece of every set the game allows, grouped under its set, with what the
piece grants and what its set grants around it. Read from your `SetItems.txt` and
`Sets.txt` in the game MPQ archives when BH starts, so the list matches what the
realm actually allows.

`.set <search>` opens the tab with that search already applied; `.sets` is a
longer alias.

Searching matches the piece's name, its base item, the base's item type and its
set's name, so `amulet` finds every set amulet and `tal ra` finds all five pieces of
Tal Rasha's Wrappings. Within a set the pieces are in the game's own order rather
than alphabetical, so a set reads head to toe. The columns are the piece's name,
its base and the level it requires.

The left and right arrows fold and unfold sets, from a set or from anything
inside it. They reach the search box instead once there is something typed in
it, since that is where they move the caret.

### Summary panel

Point at a piece and it is described beside the window: what it grants on its
own, then, under its set's name, what the set grants. The stats come from the
same tables and string files the game itself uses.

## Recipes tab

Every Horadric Cube recipe the game allows, read from game MPQ archives when BH starts.
The file carries unfinished and placeholder recipes alongside the real ones;
 only the rows it flags as enabled are listed.

`.cube <search>` opens the tab with that search already applied; `.recipe` and
`.recipes` are longer aliases for it.

Recipes are grouped, and appear in the order `CubeMain.txt` first reaches them,
recipes keep the file's order inside their group. `Makes` is what a recipe gives,
in the colour of an item of that quality, and `Takes` what goes in the cube.

Searching matches what a recipe makes, what it takes, what it does and the group
it is in, so `perfect ruby` finds both the recipe that makes one and every recipe
that spends one, `caster` finds the nine caster crafting recipes, and `ladder`
finds the recipes only a ladder character can use.

The crafting recipes are grouped under the family they belong to - `Hit Power`,
`Blood`, `Caster` and `Safety` - where available.

### Summary panel

Point at a recipe and it is described beside the window: what it makes, what it
is made from, the bonuses the result is guaranteed, and, under those, what else
the recipe does - the sockets it adds, the levels it costs, the item level the
result comes out at, and any condition on using it at all.

The bonuses are read from the same tables and string files the game itself uses
for localisation, where possible.

## Bases tab

Every base item the game drops, before anything is made of it, read from your
`Weapons.txt`, `Armor.txt`, `Misc.txt` and `ItemTypes.txt` in the game MPQ
archives when BH starts. The files carry quest pieces and rows that were never
finished alongside the real ones; only the rows flagged as spawnable are
listed.

`.base <search>` opens the tab with that search already applied; `.bases` is a
longer alias.

Bases are grouped by item type, and groups appear in the order the tables first reach them,
which walks the weapons, then the armour, then the jewellery, gems and runes.
Inside a group the bases run normal, then exceptional, then elite, and each tier in the
order it starts dropping.

After the name are the base's tier, the level, strength and dexterity it
requires, and the most sockets an item made on it can have. A base that asks for
none of something has nothing in that column. Sort by `Str` to find the lightest
elite armor, or by `Sockets` for the bases a runeword fits.

`All`, `Normal`, `Exceptional` and `Elite` over the table choose which tiers are
listed. A type with no base of the tier chosen is left out, and each heading
counts the bases of that tier alone. A base that is never upgraded, as a ring or
a rune is, counts as normal. The choice stays as you leave it until the game is
closed.

Searching matches the base's name, its item type, its tier and its three letter
code, so `elite` finds every elite base, `circlet` all four circlets, and `uap`
the Shako.

### Summary panel

Point at a base and it is described beside the window, as the game describes it
in your inventory: its damage or its defense, its durability, and what a
character needs to use it. Under those are the two things the game only ever
shows once an item has been made of it:

* **Attack speed**, on weapons. `Weapons.txt` holds it as a modifier rather than
  as a rate, so it counts down - a weapon at `[-30]` swings faster than one at `[0]`.
* **Sockets**, as the range an item made on the base can roll.

## Affixes tab

Every prefix and suffix the game can roll on a magic or a rare item, read from
your `MagicPrefix.txt`, `MagicSuffix.txt` and `ItemTypes.txt` in the game MPQ
archives when BH starts. Each row of those files is one affix: a name such as
`Garnet` is spelled on several rows, one for each kind of base and band of
levels it rolls in, and each has a range of its own.

`.affix <search>` opens the tab with that search already applied; `.affixes` is
a longer alias.

The tab is a table, one row to an affix:

| Column | What it says |
| --- | --- |
| **Name** | What the affix is called on the item. A suffix starts with `of`. |
| **Rolls on** | The kinds of base it can roll on, down to the ones it cannot: `Any Armor, Ring, Amulet (not Gloves)`. An affix only one class can carry says so on a line under them. |
| **Grants** | What it gives, worded as the game words it on an item, with the range it rolls in: `Fire Resist +21-30%`. An affix that grants more than one thing has a line for each. |
| **Magic only** | Ticked where the affix rolls on magic items alone. The others roll on rare and crafted items as well. |
| **Level** | The affix level an item needs for the game to roll it. `1-7` is an affix the game stops rolling above affix level 7, where a stronger one of the same kind takes over. |

`All`, `Prefixes` and `Suffixes` over the table choose which are listed. Beside
them, `Any base type` opens a list of the kinds of base the `Rolls on` column
names.
Tick one or more and the table keeps the affixes that can roll on any of them:
`Boots` and `Gloves` together list what either can carry. The list stays open
while you tick, and shuts at a click anywhere else. An affix of a broader kind
counts for the kinds under it, so `Boots` keeps what rolls on `Any Armor` and
drops `Any Armor (not Boots)`. The search then narrows what is left. The rows
start in the order the game's tables hold them, which runs the prefixes and then
the suffixes, each group of a kind stepping up through its levels. Click a
heading in gold to sort by that column, again to sort it the other way, and a
third time to put the rows back as they were.

Searching matches an affix's name, what it grants, the kinds of base it rolls
on, the class that alone can carry it, and `prefix` or `suffix`. Several words
find the affixes that have all of them, in any order, so `gloves fire resist`
lists the fire resistances a pair of gloves can roll. A kind of base finds the
affixes that reach it and not only the ones that name it: `helm` finds what
rolls on `Any Armor`, and `gloves` leaves out `Any Armor (not Gloves)`.

The affix level is not the level of the item or of the monster that dropped it:
the game works it out from the item's level and the level of its base, and it
is never above 99.

Charges of a skill, on the affixes that grant them, have no fixed level or
count. The game works both out from the level of the item they land on, so the
line gives the span of each: `Level 1-3 Teleport (22-27 Charges)`.

Only what the game rolls is listed. The files also hold rows that are not
spawnable, the affixes the expansion replaced, which it keeps at a frequency of
zero, and one that asks for an affix level above 99, and none of those ever
appears on an item.

## Monsters tab

Every monster the game has you fight, with its level, its life and what it
resists, read from your `MonStats.txt`, `MonStats2.txt`, `SuperUniques.txt`,
`Levels.txt`, `MonLvl.txt`, `Skills.txt`, `Missiles.txt` and
`DifficultyLevels.txt` in the game MPQ archives when BH starts.

`.monster <search>` opens the tab with that search already applied; `.monsters`
is a longer alias.

The monsters are under three headings:

* **Bosses** are the monsters there is only one of, which no area spawns of
  itself: the act bosses, the Ancients, the Smith, the monsters of the
  Pandemonium event and the like.
* **Super uniques** are always found in the same place under a name of their
  own, with modifiers that never change, as Bishibosh and Pindleskin are. Each is
  a variant of one of the monsters below.
* **Monsters** are what an area spawns from its own lists.

`Normal`, `Nightmare` and `Hell` over the list choose the difficulty the figures
are for. It starts as the difficulty of the game you are in, each time you join
one, and the Areas tab shares it. Only what is fought at that difficulty is
listed, so the monsters the last act borrows from the others in Nightmare and
Hell are not among Normal's.

`Players`, at the other end of that line, is how many players the figures are
for, from 1 to 8. Each player after the first adds half to a monster's life and
to the experience it is worth, and above Normal a sixteenth to the damage of its
attacks and to the elements they add. What a spell does is the same however
many players there are. It starts at 1 each time the game is started.

The columns after the name are the level, the life, and the six resistances: `Fi` fire, `Co` cold, `Li` lightning, `Po` poison,
`Ma` magic and `Ph` physical, each heading in its element's colour.

* A resistance of 100 or more is an **immunity**, and is written in the colour
  of its element. A lower one is white and none at all is grey.
* A level or a life that differs from one area to the next is written as a
  range. Above Normal a monster takes its level, and so its life, from the area
  it is in.
* A life range that runs to six figures is written in thousands in the list,
  `650k-660k`. The description has it in full.
* In a narrow window the level, and then the life, give their room to the names.

Searching matches the monster's name, its kind and its type, so `boss` finds
every boss, `super unique` every super unique and `undead` everything undead.

A few monsters share a name and differ in what they are, as the Oblivion Knights
of the fourth act and the fifth do. Each is a row of its own.

### Summary panel

Point at a monster and it is described beside the window. Off the list, the
monster selected is described, so click one to follow the links in its
description. The description has:

* The monster **standing**, as the game draws it and moving as it does. One the
  game has no standing animation for is shown walking.
* Its name, its kind, and whether it is undead or a demon.
* For a super unique, the monster it is a **variant of**, which is a link to that
  monster's row, and the modifiers it always has. In Nightmare it has one more
  chosen at random and in Hell two, and the description says so; what those add
  is not in the figures.
* Its level and its life.
* Its **damage**: what a hit from it does before any modifier, as the tables
  give it for its level. A monster with two attacks that differ has the second
  under the first, and an attack made with a missile, as an archer's is, says
  `ranged`.
* Under an attack, each **element it adds**: `Cold on hit`, with the hits in a
  hundred that add it where that is not all of them. Poison an attack adds is
  given as how often only, since the tables do not give a whole amount for it.
* Its **spells**: what the missile each of its skills fires does when it hits,
  by element, as `Fire spell` or `Physical spell`. Poison is given whole, with
  the seconds it takes. A spell that is held on you, as an inferno is, or that
  burns where it lies, as a wall of fire does, is given as one hit of it. A
  skill that does no damage of its own, as a curse or a heal does, is not
  listed, and neither is what a spell's splash adds.
* The **experience** it is worth, before what the game takes off for a
  character far above or below its level, and before a party shares it. A super
  unique is worth five times what the monster it is a variant of is.
* Its six resistances by name. A super unique's include what its fixed
  modifiers add.
* **Found in**: every area it is fought in at the difficulty chosen. Each is a
  link to that area on the Areas tab. Where it is stronger in some areas than in
  others, the areas are under the level and the life it has there.

To have the descriptions without the pictures, untick **Show monster images**,
under **Codex** on the Codex and Forge page of the settings window, or set it in
`BH_settings.cfg`:

```
Codex Monster Images: False
```

### Starting a Forge rule

The selected monster can be the start of a rule on the Forge's `Monsters` tab,
which marks it on the map. Click the **+** at the end of its row, or
**+ Forge rule** under its description. The Forge opens in front with the new
rule picked, and the Codex stays open behind it. `Discard` in the Forge's footer
takes it out again and `Confirm` keeps it. Like any change in the Forge, it marks
monsters on the map, and is written to its file, once you click `Save changes`.

* The rule is for that monster alone: a super unique by name, so not the
  monster it is a variant of, and any other monster in every area it is found
  in. It matches every rank and difficulty, which you can narrow in the Forge.
* It changes nothing until you give it a look, and goes last among the rules, so
  what it sets wins over every rule above it.

### What is not listed

Where the bosses and the super uniques stand is not in any table: the maps place
them. BH holds those places itself, so a realm that moved one would still see it
where the game has it.

Other things only the maps place are not in the tab at all: the tentacles of the
rivers, the Pain Worms, Baal's Festering Appendages, the Flying Scimitars, and
the traps, towers, catapults and barricades.

## Areas tab

Every area in the game under its act, with its level and how many of its
monsters are immune to each element, read from your `Levels.txt` and the monster
tables.

`.area <search>` opens the tab with that search already applied; `.areas` is a
longer alias.

The difficulty is chosen as on the Monsters tab, and is the same one. After the
name and the level are six counts, under the headings the Monsters tab uses:
how many of the area's monsters are immune to fire, cold, lightning, poison,
magic and physical damage. A count is of the kinds of monster the area spawns
from its own lists. Its bosses and its super uniques are not counted: each is
one monster in one place, and the area's description says what it resists. A
town has no level and no counts.

**Area level** over the list narrows it to a range of levels. Type the lowest
level, the highest, or both: `85` in the first box alone lists the areas of
level 85 and above at the difficulty chosen. Empty the boxes for every area.

Searching matches the area's name and its act, so `act 3` finds every area of
the third act.

The left and right arrows fold and unfold acts, as they do sets on the Sets tab.

### Summary panel

Point at an area and it is described beside the window. Off the list, the area
selected is described, so click one to follow the links in its description,
which gives its act and its level,
the count of immune monsters again, and then every monster fought there, under
`Bosses`, `Super uniques` and `Monsters`, each with its six resistances in the
same columns. An immunity is in the colour of its element.

Each monster's name is a link to its row on the Monsters tab. Following a link
either way empties the search box, and the area level boxes where they would
leave the area out, so the row it leads to is always listed.
