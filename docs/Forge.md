Forge
=====

The Forge is the window where you choose how things look on the map and what
happens to items on the ground, without editing a config file. It has four tabs:

* **Items** - rules that name, color, mark, announce or hide items, in front of
  your filter file.
* **Clickables** - the markers of chests and shrines.
* **Monsters** - the markers of monsters, by rank and by rules of your own.
* **Townsfolk** - the markers and names of the people in town.

You do not have to set anything up. Until you change something, monsters, chests
and townsfolk keep the markers they start with, and your filter file decides about
every item as it always has.

## Opening it

* `.forge` in chat opens it.
* It is in the menu of the `Tools` button, with BH's other tools. Ctrl-click the
  button to open the menu, and click `Forge`.
* For a hotkey, set `Forge window`, under **Keys** on the Forge page of the
  settings window. It has none until you do.
* `Open Forge` in the settings opens it on the tab you want: beside
  `Monster markers` and `Chest markers` on the Automap page, and beside
  `Forge item rules` on the Items page.

Click a tab to switch to it, or press `Ctrl + Tab` and `Ctrl + Shift + Tab`. Drag
the window by its title bar, and resize it by its bottom right corner. Its place
and size are remembered in `UI.ini`. Escape closes it, as does right-clicking the
title bar.

## Saving your changes

A change shows at once inside the Forge, in the lists, the previews and the
`Simulator`, but **it reaches the game only when you save**. Until then the map and
the items on the ground stay as they were, so you can try things out safely.

With something changed, the footer says `Unsaved changes` and offers two buttons:

* `Save changes` puts your changes into the game and writes them to
  [the Forge's files](#files).
* `Discard` puts everything in the Forge back as it was last saved. It asks
  first.

If your item rules would hide valuable items you can see now, the Forge
[asks first](#if-a-rule-hides-too-much).

A few things to know:

* When you have just made a rule, a tier or a name part, the footer shows
  `New rule`, `New tier` or `New name part`, with `Discard` and `Confirm`.
  `Confirm` keeps it, as does going on to another row, and `Discard` takes it out
  again. It still has to be saved after that.
* Closing the window with changes unsaved asks what to do with them.
* If a game ends first, your changes are still there, unsaved, in the next one.
* `.save` in chat saves the Forge too, and asks in the same way if it would hide
  valuable items. `.reload`, or its hotkey, reads the Forge's files again, so
  anything not saved is lost.

## Finding your way around the lists

Every tab has a list on the left and the settings of the row you picked on the
right.

* Click a row to pick it, or use the up and down arrows, `Home` and `End`.
* Click the arrow of a group to fold it, or press left and right.
* Double-click a name to change it. Enter keeps the new name and Escape leaves
  the old one.
* `Space` switches the picked rule or name part on or off.
* To move a row, point at it and drag the handle at its start, or press Ctrl with
  the up and down arrows.
* The cross at the end of a row deletes it, as does the `Delete` key. It asks
  first.
* Right-click a row for a menu. What it offers depends on the row, and can be
  `Rename`, `Enable` or `Disable`, `Lock` or `Unlock`, `Move to group` and
  `Delete`.

Rows cannot be moved while a search, or `Enabled` or `Disabled`, is hiding some of
the list. Item rules and groups can also be [locked](#locking-rules-and-groups),
which keeps them where they are.

## How a marker looks

Monsters, chests, shrines, townsfolk and items all have markers made the same way.
The settings are under `Look`:

| Setting | What it does |
| --- | --- |
| `Icon` | The shape: `Square`, `Circle`, `Diamond`, `Triangle`, `Star`, `Cross`, `Thin cross` or `Plus`. `None` draws no icon. Chests can also have `Chest`, the game's own picture of one. |
| `Size` | How big it is, from 1 to 8. |
| `Fill color` | The color inside, or none for a hollow shape. |
| `Border color` | The color of the edge, or none. |
| `Width` | How thick the edge is, from 1 to 4. |
| `Draw line` | Draws a line on the map from you to it. |
| `Line color` | The color of that line. |

A setting is only listed while it has something to act on, so `Width` appears once
there is a border.

`On the map` shows the marker as it will be drawn. Click `+` and `-` to see it
larger or smaller. That changes only the preview.

### Colors and opacity

Click a color to open `Choose color`. Pick one from the palette, drag `Opacity` to
make it see-through, and click `Done`. `Cancel` or Escape leaves the color as it
was. `No color`, for a fill or a border, takes it away.

Icons go in quarters: 25, 50, 75 or 100 percent. Lines go from 10 to 100 percent in
steps of 5. See-through lines need Glide with D2GL. Elsewhere a line is drawn
solid.

## Items tab

The Items tab has four parts, picked over the list:

* `Rules` - what to do with which items.
* `Tiers` - looks that many rules can share.
* `Names` - small changes made to the name of every item your rules show.
* `Simulator` - what your filter makes of an item, before you save.

### Forge rules and your filter file

Forge rules work alongside your [filter file](Advanced-Item-Display.md). They do
not replace it, and the Forge never changes it.

1. An item is tried against your Forge rules first, from the top of the list down.
2. **The first rule that matches decides everything** about the item: whether it is
   shown, its name, its marker, its sound and how it is announced. No later rule
   and no line of the filter file adds to it.
3. An item no rule matches goes to the filter file, exactly as before.

So put a narrow rule above a wide one. A rule for unique rings does nothing if a
rule for every ring is higher up.

The Forge starts with no rules, so nothing changes until you add one. To go back to
the filter file alone, untick `Use Forge item rules`, under **Filter** on the Items
page of the settings. Your rules are kept for when you want them again. They also
need `Item filter`, on the same page, to be on.

### Your first rule

Say you want every unique ring to stand out.

1. With `Rules` picked, click `+ Rule`. Type a name for it, and switch it on with
   the switch beside the name. A new rule starts off.
2. Under `Matches`, click `+ Condition` and choose `Items`. Type `ring` in the box
   and pick it from the list.
3. Click `+ and...`, choose `Quality`, and pick `Unique`.
4. Under `Look`, pick `T1` as the `Tier`. `In game`, at the bottom, shows the name
   and the marker the item will have.
5. Click `Confirm`, then `Save changes`.

### What a rule does

`Does` says whether the rule `Shows` or `Hides` what it matches. A rule that shows
an item can set:

| Setting | What it does |
| --- | --- |
| `Tier` | Takes the look of one of your [tiers](#tiers), or of `None`. |
| `Label` | The item's name on the ground. `%NAME%` stands for the name it would have had. See [label tokens](#label-tokens). |
| `Ping level` | How much you want it, with 0 the most. An item is marked and announced when its level is at or under `Ping tiers <=` on the Items page of the settings. |
| `Announced` | The color it is announced in: the item's own, one you pick, or `Not announced`. |
| `Sound` | A [sound to play](#drop-sounds) when it drops. `Play` lets you hear it. |
| `Tracker` | `Counted as a drop` has the [session tracker](Session-Tracker.md) and the [run tracker](Run-Tracker.md) count it. |
| `Icon` and the rest | Its [marker on the map](#how-a-marker-looks). |
| `Description` | Text added to the item's properties when you point at it. |

In a rule that has a tier, tick `Own` beside a setting to choose it for this rule
alone. Everything else follows the tier.

### If a rule hides too much

It is easy to hide more than you meant to. Runes, gems and keys all count as
`Not magical`, for instance, so a rule that hides that quality hides every rune. Your
Forge rules also come before your filter file, so a rule that hides magic items hides
the charms and jewels your filter file would have shown.

So when you save, the Forge compares what your filter shows now with what it would show
after. It asks first if you would lose sight of:

* any rune from Lem up, or any of the best uniques and set items the `Simulator` lists
* any TC87 unique, such as The Grandfather, Windforce or Tyrael's Might
* any charm, jewel, ring, amulet, key, organ, essence or token
* most uniques, most set items, or more than half of everything

It says what would be hidden and which rule hides the most of it. `Go to rule` opens
that rule, `Save anyway` saves it as it is, and `Cancel` leaves it unsaved. The rule's
own page says the same under its name while you work on it. If you change or remove a
rule that was showing items, your filter file can be what hides them. The Forge says so,
and there is no rule to go to.

Only what you can see now counts. Once you choose `Save anyway`, those items are hidden,
so changing other rules later does not bring the question up again.

It goes by your current filter level, on a level 90 character in Hell. A rule for
another filter level or for low level characters is not checked.

### Groups

Groups keep a long list tidy. Your first rule makes one called `Rules`, `+ Group`
adds another, and `+ Rule` adds to the group you are in. A group's switch turns all
of its rules off at once, and turning it on again brings back the ones that were on.
Move a rule to another group by dragging it, or with `Move to group` in its
right-click menu.

A group does not change what its rules do. They are still tried in order from the
top of the whole list down, so the order of the groups counts too.

Click a group to see all of its rules in a table:

| Column | What it shows |
| --- | --- |
| Tick | Whether the rule is on. Click it to switch the rule on or off. |
| `Rule` | Its name. |
| `Matches` | The items it is for. In red, what is wrong with a rule that has an error. |
| `In game` | How an item it matches is named on the ground, or `Hidden`. |
| `Tier` | The tier it is in. |

Click a row to open that rule.

`Search rules` over the list finds a rule by name, and `All`, `Enabled` and
`Disabled` choose which are listed.

### Locking rules and groups

Lock a rule or a group once it is right, so that you can't change it by accident.
Pick it and click `Lock` beside its switch, or right-click it and choose `Lock`.
`Unlock` is in the same places. A padlock marks what is locked in the list.

* A locked rule can be read but not changed, renamed, switched, moved or deleted.
* Locking a group locks every rule in it, and nothing can be moved in or out. A rule
  you had also locked by itself stays locked when you unlock the group.
* Nothing can be put above something locked, as an earlier rule could claim its items
  first. A new rule goes below it, or into a later group, and you are told
  which. If no group below it is free, a new one is made at the end.
* A group with a locked rule in it can't be switched on or off, moved or deleted, but
  you can still rename it and add rules below the locked one.

A lock changes nothing in game: a locked rule works as it did. It still follows its
tier, so changing the tier changes how the rule looks.

### What a rule matches

The conditions under `Matches` say which items a rule is for. A rule with none
matches every item.

Click `+ Condition` to add the first:

| Condition | Asks about |
| --- | --- |
| `Items`, `Not items` | Kinds of item, such as `Swords` or `Any armor`, or items by name. |
| `Quality` | `Magic`, `Rare`, `Set`, `Unique`, `Crafted` or `Not magical`. |
| `Stat` | How much of a stat the item has. |
| `Grade` | `Normal`, `Exceptional` or `Elite`. |
| `Ethereal`, `Identified`, `Runeword` | Whether it is or not. |
| `Sockets`, `Item level` | A range. Leave a box empty for no limit. |
| `Make` | Superior or inferior. |
| `Fool's mod` | Whether it has the Fool's modifier. |
| `Rune`, `Gem grade`, `Gem type` | Which runes or gems. |
| `Game`, `Difficulty` | The game you are in. |
| `Char class`, `Char level` | The character you are playing. |
| `Filter level` | The `Filter level` chosen in the settings. |
| `Written` | Anything else, as a filter file writes it. |

`+ and...` then adds another, and an item has to meet them all.

**To allow a choice**, point at a condition and click `+ or` at the end of its row.
The two go in a box together, and an item needs only one of them. For a rule for
unique rings and unique amulets, that would be `Quality` as `Unique` *and* a box
with one kind of item *or* the other. `A choice of two`, at the bottom of the
conditions menu, starts such a box empty.

Click the word `and` or `or` between two conditions to change the whole list from
one to the other. The cross at the end of a row takes a condition out, and
`Remove group` takes out a box with all that is in it.

`Filter level` matters only to rules that ask about it. Changing your filter level
does nothing to the others.

**An item shows its stats only once it is identified.** A rule that asks about a
stat misses unidentified items on the ground, so for uniques, sets and rares ask
for the item and the quality instead.

If a rule can never match, for instance because a range runs backwards, the footer
says `Matches nothing` and why.

### As text

`As text`, under the conditions, is the same condition written as in `BH.cfg`, such
as `rin UNI`. Copy it to share a rule, or paste one in and the rows follow. A part
the rows have no way to show is kept in a `Written` row. The language is described
in [Advanced Item Display](Advanced-Item-Display.md).

### Tiers

A tier is a look with a name: a label, a ping level, a sound, a marker and the rest.
Every rule in a tier shares it, so changing the tier changes them all.

The Forge starts with six, from `T1`, the most wanted, to `T6`. Change them, rename
them, delete them or add more with `+ Tier`. Deleting a tier does not change how its
rules look. Each keeps the look as its own.

### Names

Name parts change the names of all the items your rules show, a little at a time.
One colors rares yellow, another puts `Eth` on ethereal items, and another adds the
number of sockets. The Forge starts with the ones the shipped filter uses, and
`+ Name part` adds one of your own, which starts off.

`Does` chooses what a part does: color the name, go before it, after it or around
it, or replace it. `With` is what it does it with, and `Matches` which items it is
for. Unlike rules, every part that matches is used, in order from the top. The
rule's own `Label` goes on last, around the result.

Name parts are for items your Forge rules show. An item your filter file names is
named by the filter file alone.

### Label tokens

A token is a word between percent signs that stands for something about the item, or
for a color. Type `%` in a `Label`, `With` or `Description` box and a list of them
opens. Type more to narrow it, use the arrows, and press Enter or Tab or click to put
one in. Escape hides the list and `Ctrl + Space` brings it back.

`%RED%%NAME% (%ILVL%)`, for instance, is the item's name in red with its item level
after it.

| Token | Stands for |
| --- | --- |
| `%NAME%` | The name so far. Leave it out and the label is all there is. |
| `%BASENAME%`, `%CODE%` | The name and the code of its base |
| `%ILVL%`, `%ALVL%`, `%CRAFTALVL%` | Its item level, its affix level, and the affix level if it were crafted |
| `%LVLREQ%` | The character level it needs |
| `%SOCKETS%`, `%USEDSOCKETS%` | Its sockets, and how many are filled |
| `%PRICE%` | What it sells for |
| `%WPNSPD%`, `%RANGE%` | A weapon's speed and reach |
| `%RUNENAME%`, `%RUNENUM%` | A rune's name and number |
| `%GEMTYPE%`, `%GEMLEVEL%` | A gem's type and grade |
| `%STAT-39%` | The value of a stat, by its number. Type `%STAT-` to pick one by name, or see [Stats](Stats.md). |
| `%NL%` | A new line |

The colors are `%WHITE%`, `%RED%`, `%GREEN%`, `%BLUE%`, `%GOLD%`, `%GRAY%`,
`%BLACK%`, `%TAN%`, `%ORANGE%`, `%YELLOW%`, `%PURPLE%` and `%DARK_GREEN%`. With Glide
there are also `%CORAL%`, `%SAGE%`, `%TEAL%` and `%LIGHT_GRAY%`. A color runs until
the next one.

### Import

`Import` brings in lines from a filter file, whether one line somebody posted or a
whole filter. It is over the list on `Rules` and on `Names`.

1. Pick `Paste` and paste the lines, or `Filter file` and choose one of the filters
   you have.
2. Choose the group they go `Into`, and whether they come in `Switched on`. Lines
   under `#region` headings keep those headings as their groups instead. A group that
   is locked, or that comes before something locked, is not offered.
3. Look over the table. Every line is listed with what it `Becomes`: a rule, or a
   name part if the line only changes the name and carries on. Untick what you do not
   want, and click a line to see it in full with a preview.
4. Click `Confirm`, then `Save changes`. `Discard` leaves without adding anything.

`Show` narrows the table to lines that are `New`, those `Already in` the Forge, or
those with `Errors`. Tick `Include lines commented out` to bring those in as well,
switched off. A rule takes its name from the comment beside or above its line.

The filter file itself is not changed, and still decides about whatever your rules
do not match.

### Simulator

`Simulator` shows items as your filter would name and mark them, with changes you have
not saved yet included.

Over the list, choose what is shown:

* `All` shows every item in the list together. Switch between `List` and
  `On the ground`, which lays them out on the star of the Chaos Sanctuary with their
  labels as you see them in game with Alt held. Click an item to open it. Hidden items
  lie there without a label.
* `Picked` shows the one you click in the list.
* `Last hovered` is the last item you pointed at in your inventory, your stash or a
  shop.

The list has two parts:

* `Your items` are ones you make yourself.
* `Presets` are ready made: `Runes`, `Uniques and sets` and `Bases`.

To make an item, click `+ Item` and type part of its name, such as `shako` or
`griffon`, then pick it. It starts out as it would drop: a base is normal, a ring, an
amulet, a jewel or a charm is magic, and anything magic or better is unidentified. Then
set its `Quality`, `Sockets` and `Item level`, tick `Ethereal`, `Identified` or
`Runeword`, and click `+ Stat` for each stat it should have.

With one item shown, `In game` has its marker on the map and its label on the ground, and
`What the filter does` explains the result. `Decided by` names the rule, or the filter
file and its line, `Name parts` lists the ones that changed its name, `On ground` says
when it is hidden, and `On map` says from which ping level it is marked. `Go to the rule`
opens the rule, and `Copy to your items` makes a copy of a preset you can change.

If a rule does not do what you expect, look here first: `Decided by` shows whether
another one got to the item before it.

### Drop sounds

A tier or a rule can play a sound when its item drops. **Sounds are off until you
turn them on**: tick `Drop sounds`, under **Filter** on the Items page of the
settings.

Pick one in the `Sound` list and click `Play` to hear it. The list has the sounds
the game makes for a `Rune`, a `Gem`, a `Ring` and so on, others of the game's such
as `Level up` and `Quest done`, and then your own.

* An item's sound plays once, as it first drops, and only if the item is within your
  `Ping tiers <=`.
* If several items drop at once, only the best one's sound plays: the one whose tier
  is highest in your list of tiers. A rule with no tier comes after all of them.
* How loud they are follows the game's own sound volume.

**To add sounds of your own**, put `.mp3` or `.wav` files in the `sounds` folder
beside `BH.dll`, then reload the config with `.reload` or restart the game. Save
your changes in the Forge before you reload. Each file is listed by its name,
without the extension.

* A sound longer than 10 seconds is cut off there.
* A WAV can be 8, 16, 24 or 32 bit PCM, or 32 bit float.
* If you give your rules to someone else, they need a file of the same name to hear
  the sound. For a file that is missing, the Forge says `Not in the sounds folder`.

## Clickables tab

### Chests

There is a marker for each of these:

| Marker | What it is for |
| --- | --- |
| `Regular chests` | Chests that need no key |
| `Locked chests` | Chests that need a key |
| `Super chests` | The chests in Lower Kurast's huts, and others like them if you choose |
| `Containers` | Barrels, urns, corpses, racks and anything else with loot in it |
| `Trapped` | Anything trapped, and barrels that explode |

They are drawn while `Show chests`, under **Chests and shrines** on the Automap page
of the settings, is on. All start as a small white square but super chests, which
have the game's picture of a chest and a line to them.

`Mark super chests in` chooses where super chests are marked. It starts at
`Lower Kurast`. `Every area` adds the super chests of every other area, and sparkly
chests with them.

A super chest is marked as soon as you are in its area, before you get near it. Once
opened, its marker is gone for the rest of the game.

### Shrines

No shrine has a marker until you add one. Click `+ Shrine` and pick a kind, such as
`Experience` or `Gem`. Each comes with a shape and a color to start from, which you
can change like any other marker. Delete the marker to stop marking that kind.

A shrine is marked once you are near it, since the game does not say what a shrine
does before then. Its marker goes when the shrine is used and comes back once it has
recharged.

Shrine markers need `Custom shrine markers`, under **Chests and shrines** on the
Automap page. It is on by default.

## Monsters tab

Monsters are marked while `Show monsters`, under **Monsters** on the Automap page of
the settings, is on.

`By rank` sets the marker for every `Normal` monster, `Minion`, `Champion` and
`Boss`. A minion is one of the pack that follows a boss, and bosses are uniques and
super uniques. To leave ordinary monsters off the map, untick
`Include normal monsters` in the settings.

`Rules` change that for the monsters you choose. Click `+ Rule`, say what it is for
under `Matches`, and give it a `Look`:

| Setting | Asks about |
| --- | --- |
| `Monsters` | Which ones. Tick as many as you like. The list has the `Ubers`, the `Super uniques` and then the rest, and can be searched. |
| `Rank` | Normal, minion, champion or boss |
| `Difficulty` | Normal, Nightmare or Hell |
| `Modifier` | One a boss can have, such as `Extra fast` or `Conviction aura` |
| `Level` | A range of monster levels |

* What you leave alone matches everything, so a rule with only `Hell` ticked is for
  every monster in Hell.
* A rule can change the icon, the line or both. Leave `Icon` or `Line` at `Unchanged`
  and the monster keeps the one it already had.
* To hide a monster, set its `Icon` to `None`, and its `Line` too if it has one.
* **Unlike item rules, every monster rule that matches is used**, from the top down.
  Where two set the same thing, the lower one wins. So put the wide rules first and
  the special cases last.

The list starts with a rule for the Cow King's herd. If you have set monster colors
in `BH_settings.cfg`, as [Customize Monster Colors on Map](Monster-Colors.md)
describes, it starts with rules for those too. Once you save rules of your own, the
Forge's are the ones used.

## Townsfolk tab

Townsfolk start as the game draws them. `All townsfolk` sets one marker for everyone,
whether their names are drawn with `Show name`, and the `Name color`.

Everyone is also listed below by act, with those who live in several under
`More than one act`. Give someone their own marker or name color to pick them out, or
set their `Name` to `Hidden` or `Shown`. What you leave at `Unchanged` follows
`All townsfolk`.

Names also need the game's own `Show Names` automap option. With that off, none are drawn.

## Starting a rule from the Codex

In the [Codex](Codex.md), pick a unique, a set piece, a base or a monster and click
the **+** at the end of its row, or `+ Forge rule` under its description. The Forge
opens with a rule for it already made.

* A rule for an **item** starts switched off, at the top of the group you last used,
  or below whatever is [locked](#locking-rules-and-groups) there.
  Choose its look, switch it on and save. Uniques that share a base cannot be told
  apart until they are identified, so a rule from one unique ring is for all of
  them. See [starting a Forge rule from an item](Codex.md#starting-a-forge-rule-from-an-item).
* A rule for a **monster** goes last in the list and changes nothing until you give
  it a look. See [starting a Forge rule](Codex.md#starting-a-forge-rule).

## Settings

The Forge's own settings live in the window. These, in `BH_settings.cfg`, are the ones
around it, shown with their defaults:

```
Show Forge: True, None
Use Forge Item Rules: True
Item Drop Sounds: False
Customize Shrines: True, None
```

* **Forge window** - whether there is a Forge window at all, and the hotkey that opens
  it.
* **Use Forge item rules** - uses your item rules in front of the filter file.
* **Drop sounds** - plays the sounds your rules and tiers have.
* **Custom shrine markers** - draws the shrine markers.

## Files

What you make in the Forge is kept in two files, in the `BH` folder beside `BH.dll`:

| File | What is in it |
| --- | --- |
| `BH\forge-items.json` | Item rules, tiers, name parts and your own test items |
| `BH\forge-markers.json` | The markers of chests, shrines, monsters and townsfolk, and the monster rules |

* Copy them to keep a backup, or to bring your setup to another install.
* Delete one to start that part again from scratch. Do it with the game closed.
* If you edit one by hand and make a mistake in it, a red line across the Forge says
  where. BH leaves the file alone until it is put right, so nothing in it is lost.
* Several game clients can use the same files. Each saves only what was changed in
  it.

## Related

* [Advanced Item Display](Advanced-Item-Display.md) - the filter file, and the
  language conditions are written in
* [Codex](Codex.md) - look up an item or a monster and start a rule from it
* [Customize Monster Colors on Map](Monster-Colors.md) - the older way to color
  monsters
* [Stats](Stats.md) - the number of every stat
* [Session Tracker](Session-Tracker.md) - counts the drops your rules ping
