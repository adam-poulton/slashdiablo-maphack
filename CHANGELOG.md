Changelog
=========

All notable changes to slashdiablo-maphack. Versions match the `VERSION` string
in [BH/Constants.h](BH/Constants.h); releases are tagged `v` plus that number.
A release candidate adds a suffix, as in `v1.11.0-rc.1`, and is published as a
GitHub pre-release with the notes under `# Unreleased`.

# Unreleased
* Settings and their descriptions are reworded to say plainly what each one does, in fewer words and without assuming you know the terms. Many have a new name, such as `Item filter` for `Advanced item display`, `Reveal the map` for `Auto reveal map`, `Give up joining after` for `Fail to join after` and `Walk only` for the new walking hotkey. What you have set is kept.
* One dropdown, `Announce items in chat` under `Notifications` on the Items page, takes the place of `Item drop notifications`, `Item close notifications`, `Item detailed notifications` and `Verbose notifications`. It names the items your filter marks as they drop, or as they drop and as you come near them, or none. It starts as your old switches had it. An item is always given its full name, in the color its filter rule asks for, or in the color of its quality where the rule asks for none.
* One dropdown, `Fill in game name` under `Creating a game` on the Lobby page, takes the place of `Autofill last game` and `Autofill next game`: `Off`, `Last game`, or `Next game`, which adds one to your last game's number. It starts as your old switches had it.
* `Give up joining after` is in seconds, in place of milliseconds.
* `Filter file`, `Filter level` and `Ping tiers <=` on the Items page are grayed out while the item filter is off, since they do nothing then. Its switch is the tick box on the `Filter` heading.
* `Monster resistances and life` is under `Overlays` on the Screen page, since it is drawn at the top of the screen and not on the automap.
* Remove `Path` from the path colors on the Automap page. It colored a line BH no longer draws.
* An item of your own in the Forge's `Tester` says what it is with the same list a rule and a name part say what they match with. Its rows start with `and` and stand in the columns a rule's do, more is added with `+ and...`, and its menu lists what can be said of an item in the order a rule's menu does. Under the rows is `As text`, where the item can be typed or pasted as a `BH.cfg` condition, such as `rin UNI`, and a range that runs backwards is named under it.
* `Show missiles` no longer marks what a missile leaves lying once it is over. The blood of a kill, and a corpse burst by Corpse Explosion, Raise Skeleton or Raise Skeletal Mage, stayed on the automap as missile marks for minutes afterwards, and piled up over a fight. They are marked while they fly and no longer once they have landed.
* Add `Rainbow` to the `Text color` of `Automap text`, on the Automap page. It runs red, orange, yellow, green, blue and purple along each of the automap's lines, always moving. It is drawn with `Automap text` ticked, as the other colors are, and a line's own color codes still win over it.
* Add `Skip loading screens`, under `Scene` on the Screen page, on by default. Taking a waypoint or a portal to another act, or the way on at the end of one, keeps the game on the screen while the new act loads, in place of the loading screen that showed for about half a second. A game is joined without one too: the screen stays black until the game is up, and a join slower than half a second shows the loading screen from then on. Drawing the loading screen held a single player game back by 0.05 to 0.15 seconds.
* A game is on screen sooner after you join it: 0.2 to 0.3 seconds sooner in single player, for every game after the first. BH keeps what the game reads from its data files in memory, so the next game does not read and unpack the same files again, and it finds the game's text through an index in place of the search the game repeats thousands of times as a game loads. `Faster loading`, under `Joining and leaving` on the Lobby page and on by default, turns both off.
* The item filter is read about a quarter of a second quicker, which comes off the first game you join and off every reload of the filter.
* Add `Reveal at game start`, under `Reveal` on the Automap page. Tick the areas you want revealed when the game starts, in any act, so the wait is at the start and not when you get there. Each act's town and wilderness is one entry, and so are all seven of Tal Rasha's tombs. Nothing is ticked to begin with.
* The automap reveal holds the game up far less. A waypoint to another act takes 0.2 to 0.35 seconds, down from 0.3 to 1.0, and a game joined with `How much to reveal` on `Every act` is revealed in under half a second, down from about three. A dungeon is now revealed as you enter it: `Whole act` reveals the town and wilderness you are in, and `Every act` also reveals every other act's when the game starts. `Area names` names the exits of the map you are on.
* The Settings window is laid out by what you are setting up, not by the kind of setting. A list down its left side replaces the `Map`, `Display`, `Filter`, `Input` and `Lobby` tabs with eleven pages: `Automap`, `Screen`, `Items`, `Vendors` and `Controls` under `Game`, `Session`, `Race`, `Codex` and `Forge` under `Tools`, and `Lobby` and `Interface` under `BH`. A feature's switches, colors and hotkeys are together on its page, so a hotkey is beside the setting it belongs to, not on a tab of hotkeys. Every setting is under a heading, and the headings start open: click one to fold it away. Ctrl+Tab and Ctrl+Shift+Tab turn the pages, a search still finds a setting on any page and says which page and heading it is under, and picking a page ends the search.
* In the Settings window, a section that one setting switches on and off as a whole has that switch in its heading, as a tick box before its title, in place of a row of its own: `Monsters`, `Missiles`, `Paths` and `Automap text` on the `Automap` page, `Experience meter` on `Screen`, `Shop highlights` on `Vendors`, `Filter` and `Chat links` on `Items`, and the tracker, timer and HUD sections of `Session` and `Race`. Its hotkey is in the column of hotkeys beside it. With the keyboard on such a heading the space bar switches it and Enter folds it. A window wide enough lays a page's sections in two columns, each section whole in its column, and folding one never moves another across. The sections you fold stay folded the next time you play. A window dragged too narrow for the list of pages shows the pages in a dropdown above the page instead, so the window can be much narrower than it could. The names of the settings in a section start in one column whether or not a setting has a tick box.
* The Settings window has a `Hotkeys` page, the last under `BH`, that lists every hotkey BH has under the name of the page it is set on. A hotkey can be set from either place, and it is the same hotkey. A hotkey that nothing is bound to says `Not set` in grey, in a fainter box, until the mouse or the keyboard is on it, so the keys that are set stand out. Two settings bound to the same key are both edged in amber, and resting the mouse on either says what else is on that key and which page it is on.
* In the Settings window, how a HUD looks is one `Appearance` row, which shows the HUD's text and panel as the HUD draws them and follows each change. Click it to open its text size, colors and background under it, and again to put them away. They start put away whenever the window opens, and a search finds them all the same. There is one under `HUD` on the `Session` and `Race` pages, `Experience meter` on `Screen` and `Automap text` on `Automap`. What is set in another window has a row with a button that opens it on the right tab: `Open Forge` under `Monsters` and `Chests and shrines` on the `Automap` page and `Filter` on `Items`, `Open Race` under `Race timer`, and `Open Session` under the Session page's `HUD`.
* The Settings window's search finds a setting by the page and section it is on and by what it does, as well as by its name, and takes several words, each of which has to be found: `gambling` lists the settings under `Gambling`, `automap color` the colors on the `Automap` page, and `solid` the background opacities, whose description says how solid the panel is. A word of a page, a section or a description is matched from its start. The keyboard brings up the description of the row it is on, as the mouse resting on its name does, until the mouse moves. Dropdowns are wide enough to show their longest value whole, and the text boxes beside them are as wide.
* Something you have just made in a window is answered in the window's footer, which names it beside `Discard` and `Confirm` until you pick one, so a window has one row of buttons. A new rule on the Forge's `Items` or `Monsters` tab, whether from `+ Rule` or the Codex, turns the footer to `New rule`: `Discard` takes the rule out again, with the group made to hold it if there was one, and picks the row you were on before, and `Confirm` keeps it, as does picking another row. The footer then offers to save it with whatever else is unsaved. A tier from `+ Tier` and a name part from `+ Name part` are `New tier` and `New name part` in the same way. Lines brought in with `Import` name what they add in the footer, as `Import 3 rules and 1 name part`. A route being changed in the Race window is `Editing route`, or `New route` for one just made, in place of `Done`, `Cancel` and the footer's `Revert changes`: `Confirm` goes back with the route as it stands, and `Discard` goes back with it as it was before, or without it if it was just made.
* The Codex's `Runewords`, `Uniques`, `Sets`, `Recipes` and `Bases` tabs are tables, with the description of the row in hand still beside them. Uniques and set items have their base and the level they require in columns of their own, runewords their runes and level, recipes what each makes and what it takes, and bases their tier, the level, strength and dexterity they require and their most sockets. Click a heading in gold to sort by it, again to sort the other way, and a third time to put the rows back. Sets, recipe groups and base types are headings that fold, with a count of what is under each, and sorting orders the rows under each heading. `Group by base type` on the Uniques tab gathers the uniques under the kind of item each is, such as `Polearm` or `Ring`, in headings of the same sort. `All`, `Normal`, `Exceptional` and `Elite` on the Bases tab choose which tiers are listed. See [Codex](docs/Codex.md).
* Add an `Affixes` tab to the Codex: a table of every prefix and suffix the game can roll on a magic or a rare item, with its name, the kinds of base it rolls on, what it grants and the range it rolls in, whether it is for magic items only, and the affix level an item needs to roll it. `All`, `Prefixes` and `Suffixes` choose which are listed, `Any base type` opens a list to tick the kinds of base the table is narrowed to, and a click on the `Name`, `Rolls on`, `Magic only` or `Level` heading sorts by it. Search by name, by what an affix grants or by a kind of base, with as many words as you like: `gloves fire resist` lists the fire resistances a pair of gloves can roll. `.affix` opens the tab. See [Codex](docs/Codex.md).
* Add shrine markers. The Forge's `Clickables` tab has a `Shrines` section under the chests, which are now under `Chests`. No shrine is marked to begin with: `+ Shrine` lists the kinds that have no marker yet, from `Refilling` to `Poison`, and the one you pick is added to the section with a marker to restyle, so each kind can be added once. The cross on its row takes it out again. A shrine of a kind you have added is marked while it is in the active area around you, as items on the ground are, since the game does not say what a shrine does before then, and not once it has been used, until it recharges. A marker starts as a shape for the sort of shrine it is, in a colour of its own among those of that shape: a plus for one that refills, a diamond for a boost, a star for the Skill and Experience shrines, a circle for the Portal, Gem and Monster shrines, and a triangle for the Fire, Exploding and Poison shrines. `Custom shrine markers`, under `Chests and shrines` on the Automap page, on by default, is what draws them: with it off the markers are kept and every shrine is left as the game shows it.
* Add quick cast, under `Skills` on the Controls page. With `Quick cast with skill keys` on, pressing a skill's hotkey uses the skill at the cursor as well as selecting it, and holding the key goes on using it for as long as it is down, as fast as the skill's cast rate and delay allow, the same as holding down the mouse button the skill is on. A skill on the left button is used standing still, as with `Shift` held. A hotkey bound to the mouse wheel casts once. Nothing is cast while the cursor is on an open panel or a BH window, or holds an item. With `Quick cast with mouse buttons` on, a held mouse button goes on taking what is under the cursor as its target, where the game keeps to the one the button went down on and takes none at all once a click has landed on open ground. A hold of the left button that began as a walk stays a walk. Both are off by default, and each can be given a hotkey to switch it on and off. With either on, `Quick cast finds corpses` uses a skill that needs a corpse, such as Corpse Explosion, Raise Skeleton, Revive or Find Item, on the corpse under the cursor, or else on the nearest one within ten yards of it, one corpse after another while held. `Quick cast Enchant on allies` sends a held Enchant to the ally nearest the cursor that is without it, within twenty yards and yourself included, and once all have it goes round them again to renew it.
* Add `Dark lava`, under `Scene` on the Screen page, off by default. It draws the lava of the River of Flame and the Chaos Sanctuary black with a few drifting embers, in place of bright and churning, which is easier on the eyes. It is the look of the `Remove Eye Straining Lava` data patch from lewds.site, with no files to add to the game's `data` folder and no `-direct -txt` needed, and it turns on and off at once from the Settings window or a hotkey.
* Add a `Walk only` hotkey. Hold it and left click to walk to where you click, whatever is under the cursor, so you can make your way through monsters without attacking one by accident: nothing there is attacked, talked to, opened or picked up, and `Shift` does not hold you in place. Holding the button down keeps you walking after the cursor as usual, and the right button still uses its skill on what it is over. `Teleport past objects` does the same for Teleport without a key: with Teleport on the right button, a right click teleports to where the cursor is, so a chest or a shrine passing under the cursor no longer stops you while the button is held. Both are under `Movement` on the Controls page. The hotkey has no key until you give it one, and the teleport setting is on by default.
* Buff icons count down how long the buff has left, across the foot of the icon: seconds in the last minute, minutes and seconds under ten minutes, and whole minutes above that. The time is exact for every buff but a war cry from another barbarian: Shout, Battle Orders and Battle Command last longer for the points their caster has in the other two, which the game does not send. Such a cry is timed by taking the barbarian to have put every point their level gave, and those of the quests of the difficulties before the game's, into Battle Orders, then Shout, then Battle Command, which may not be how they spent them. Once BH has watched one run out, the next of the same skill and level counts down from how long that one lasted. Curses count down in gray, since they can be lifted early. `Buff timers`, under `Overlays` on the Screen page and on by default, turns them off.
* Add `Monsters` and `Areas` tabs to the Codex. `Monsters` lists every boss, super unique and monster with its level, its life and its fire, cold, lightning, poison, magic and physical resistance at the difficulty you pick, and shows the one selected standing as the game draws it, over what it is, the damage its attacks do, the elements they add, what its missiles and spells do, the experience it is worth and the areas it is found in. `Players` scales the life, the damage and the experience to a game of up to eight players. `Areas` lists every area under its act with its level and how many of its monsters are immune to each element, and `Area level` narrows the list to a range of levels. An area's description lists its bosses, super uniques and monsters with what each resists. A monster's areas and an area's monsters are links to each other, and a super unique links to the monster it is a variant of. `.monster` and `.area` open the tabs. Click the plus at the end of a monster's row, or `+ Forge rule` under its description, to start a rule for that monster alone on the Forge's `Monsters` tab, which opens in front with the rule picked and last in the list, ready for you to give it a look. `Show monster images`, on the Codex page and on by default, turns the pictures off. See [Codex](docs/Codex.md).
* The pane beside the Codex's list describes the row you point at while the pointer is on the list, and the row you selected anywhere else, so the rows you cross on the way to the pane no longer change what it says or what its links and `+ Forge rule` are for.
* Link items in chat. With the chat box open, hold `Shift` and click an item, in a panel or on the ground, to put it in your message, where it reads as the item's name in brackets, in its colour, and goes with one backspace. Others running BH see the name in the chat lines, the message log and over your head, and in the Battle.net lobby's chat, whispers included, with the item's tooltip while the cursor is on it. `Link items in chat` and `Link key` (Shift, Ctrl or Alt) are under `Chat links` on the Items page.
* Add a `Tools` button, which takes the place of the `Codex` button. `Ctrl+click` it for a menu of BH's tools (`Codex`, `Forge`, `Race` and `Session`), each with its hotkey, and click one to open it or bring it to the front. A closed tool no longer has a button of its own, so there are two buttons to arrange, `Tools` and `Settings`, however many tools there are. `Tools` starts where your `Codex` button was. `Tools menu` on the Interface page opens the menu from the keyboard, and `Show Tools button` beside it takes the button off the screen.
* The Codex shows an item's picture over the description of a unique, a set item or a base, with the artwork and the color it has in your inventory. Where the description floats beside a narrow window, the picture is left out if the two would be taller than the screen. `Show item images`, on the Codex page and on by default, turns the pictures off.
* `Look`, `Matches` and `Name` in the Forge's editors fold away, so you can work on one part at a time. Click anywhere along a heading to shut or open it, or press the left and right arrows with the keyboard on it, and what is under it slides into place. A part you fold stays folded as you pick other rows in that tab, until the game is closed. `Window animations` on the Interface page turns the slide off.
* Start a Forge item rule from the Codex. Select an item on the `Uniques`, `Sets` or `Bases` tab and click the plus at the end of its row, or `+ Forge rule` under its description. The Forge opens in front with a new rule for that base, and for that quality where the item is a unique or a set piece, so it matches the item before it is identified. Others of the same quality on the same base match it too: a rule made from any unique ring is for every unique ring, and is called `Unique Ring`. It goes first in the group you last had in hand, and is off until you switch it on.
* The description of the item selected in a narrow Codex no longer covers a window you have since brought in front.
* Pasting a `BH.cfg` line into the Forge's Items tab has a form of its own, with a name for the new rule, a switch to turn it on, and `Submit` and `Cancel`. The box grows and wraps to show the whole line. A line that can't be used says why in a red banner, which now also covers a condition BH can't read and several lines pasted at once.
* Right click a rule or group in the Forge's Items tab for a menu to rename it, enable or disable it, move a rule to another group, or delete it. `Move to group` opens a list of the other groups that you can search by typing. Tiers, name parts, your own items in the `Tester` and the Monsters tab's rules have a menu too, with what applies to them.
* Double click a name in the list on the Forge's Items or Monsters tab to change it there. `Enter` or a click elsewhere keeps the new name, and `Escape` leaves the old one.
* A rule, group, tier, name part or tester item you add in the Forge has its name ready to type.
* Pasting into any of BH's text boxes turns line breaks into spaces.
* Clicking a button or link whose menu is open shuts the menu, in place of opening it again.
* A right click or a turn of the mouse wheel anywhere on an open BH window, menu or dropdown list stays there, in place of using a skill, switching skills or acting on an item behind it.
* `Shift+click` on an open BH window no longer identifies an item behind it.
* Letting go of a mouse button over a BH window, after pressing it in the game, ends the walk or the skill it was held for.
* What BH's new tools keep is in a `BH` folder beside `BH.dll`: `forge-markers.json`, `forge-items.json`, `race-routes.json`, `race-bests.json` and a `sessions` folder. `BH.cfg`, `BH_settings.cfg` and `BH_accounts.json` are where they were. If you ran a development build of this version, move `BH_forge.json`, `BH_items.json`, `BH_routes.json`, `BH_runs.json` and `BH_sessions` there under their new names to keep what they hold.
* A crash while `BH_settings.cfg` is being saved no longer leaves half a file, and two clients saving it at once no longer lose each other's changes.
* Fix a text setting with a `/` in it, such as a default game description, keeping the end of its old text in `BH_settings.cfg` when it was changed.
* A rule in the Forge's `Items` tab is edited on one page that scrolls, in place of the `Matches`, `Tree` and `Look` tabs. Its name and its switch stay at the top. Under them is how its item looks: whether it is shown or hidden, then its tier, label, ping level, announcement, sound, tracker, marker and description. Under that is what the rule matches. A rule that hides its item has no look to set and shows none. In a window dragged wider, the fields that fit side by side are laid in two columns, which the two previews under the page line up with.
* What a rule or a name part matches is built a condition at a time. `+ Condition` opens a menu of the things there are to ask (items, quality, a stat, sockets, the class you are playing and the rest), and the one picked becomes a row holding only what it needs filled in. The cross at the end of a row takes it out. Each row after the first starts with `and` or `or`, so the rows read down as a sentence: an item has to pass rows joined by `and`, and any one of rows joined by `or`. Point at a row and click the `+ or` at its end to give that row alone an alternative, which puts the two in a box of their own; in a box of alternatives it is `+ and`. Boxes go as deep as a condition needs, each has its own link at its foot to add to it, and one left with a single row goes. Click an `and` or an `or` to turn its whole list to the other. `A choice of two` at the foot of the menu starts a box from nothing. `As text` under the rows is the same condition as `BH.cfg` writes it, to read, type over or paste into, and anything the rows cannot hold is kept as a `Written` row.
* A Forge condition on one of the game's own stats is picked by name. `Other item stat` and `Character stat` are at the foot of the list of stats: click `Which stat` and type part of a name, such as `demons` or `leech`, to find it. The stat's number is beside its name, and typing a number still finds it. A rule shows and names such a stat in words too, so `STAT60>4` reads `Life stolen per hit 5+`, and life, mana and stamina are asked for in points, where the game counts 256 to a point. The stats listed for `%STAT-%` have the same names, so no two read alike.
* A group in the Forge's `Rules` list only keeps rules together: it has a name and a switch that turns every rule in it off at once, and asks nothing itself. A group given a condition by an earlier build has it added to each of its rules.
* The marker of a Forge item rule or tier shows only the rows its icon has a use for: a size and colours for a shape, a border's width once the border has a colour, and a line's colour once the line is drawn.
* Add a `Townsfolk` tab to the Forge, where you style everyone who can be talked to on the map. `All townsfolk` sets the marker they share, with the icon, size, colours, border and line the other tabs offer, and whether their names are drawn over it and in what colour. Under it is each person by name, from Deckard Cain, who is one entry for every act, to Qual-Kehk. Pick one to give them a marker, a line, a name colour or a hidden name of their own; whatever is left at `Unchanged` follows `All townsfolk`. The preview shows the marker with the name over it, in its colour. They start as the game draws them, and the game's own `Show Names` automap option still turns every name off.
* A `Cross` with no fill and a border a pixel wide is drawn exactly as the game draws its own X, wherever it is used: for townsfolk, monsters, clickables and items.
* The Forge's tabs are laid out alike. The list is the same width in each and widens with the window, so more of a rule's name shows. Beside it, every marker and rule has its look under `Look` and what it is for under `Matches`, which on the `Clickables` tab says what the kind you picked covers. A marker's preview stands beside its settings, and where there is the room the settings are in two columns, with a border's width and a line's colour beside what they belong to. The Forge opens wide enough for that the first time, and can be made less tall than before.
* The Settings window lays its settings in two columns once it is dragged wide enough, so a setting's control is not far from its name. In the Race window the times spread out with the splits' names as it is widened.
* A marker's preview in the Forge is one box in place of two. It draws a shape at the size the map does, and `-` and `+` in its corner magnify it, up to six times, where its border and fill are hard to make out. On the `Items` tab it stands beside the item's name as the game would show it, under the page, where both stay in view as the page scrolls.
* A window's footer has more room, and once you have changed something in it says `Settings updated` beside a green tick, with a `Revert changes` button that puts things back as they were when the window opened. It is in the Settings window and the Session window. Each puts back only what that window changes. What a tab says of what it shows, such as a count, is now at the left of the footer.
* A menu opened low on the screen opens upward, in place of over the button it was opened from.
* Typing `%` in a Forge label, a name part's text or a description lists the tokens it can hold, such as `%ILVL%`, `%SOCKETS%` and `%GOLD%`, under the box. The list narrows as you type, each colour shows its swatch, and beside the list is what the token picked or under the mouse stands for. The arrows, `Page Up`, `Page Down` and the wheel move through it, `Enter`, `Tab` or a click puts the token in, and `Escape` puts the list away; `Ctrl+Space` brings it back. Once `%STAT-%` is in, the list turns to the stats it can name, each by its name and its number in `ItemStatCost.txt`: type digits to narrow it by number or words such as `fire` to find a stat by name, and the one you pick writes its number in, as `%STAT-39%`. Beside the list is the stat's description, as the wiki's `Stats` page has it.
* A Forge rule or tier can make a sound of your own, such as one of Path of Exile's alert sounds: put an `.mp3` or `.wav` in the new `sounds` folder beside `BH.dll` and reload the config, and it is listed at the foot of the `Sound` list by its file name without the extension, numbered names in the order of their numbers (`AlertSound2` before `AlertSound10`). It plays as loud as the game's own `Sound` slider plays its sounds, or not at all with it at zero, and one longer than 10 seconds is cut there. A filter keeps it by its file name, and a rule whose file is not in the folder says so under its `Sound` rather than playing nothing silently.
* The Forge's `Rules` list shows each group as a heading over its rules, which are set in under it beside a line down from the group's arrow, so it is plain which group a rule is in. The line beside the group of the rule you are editing is brighter. Click a group's arrow, or press the left and right arrows, to fold its rules away and open them again; a folded group says how many rules it hides, and the left arrow on a rule goes up to its group.
* A search box over the Forge's `Rules` list leaves the rules whose names hold what you type, with their groups, and every rule in a group whose name holds it. `All`, `Enabled` and `Disabled` under the box show every rule, only those in use, or only those that are not, with the groups they are in; a rule in a group that is off counts as disabled. One you switch stays in the list until you pick another. The footer says how many rules match.
* A colour can be drawn see-through. The colour picker has an `Opacity` slider for every colour in the Settings window and for the fill, border and line of every marker in the Forge, and the swatch beside a colour's name shows it at its opacity. A colour drawn as lines (the experience and active area rings, the AutoTele paths, a marker's line) slides from 10% to 100%; one drawn as boxes (missiles, a marker's fill and border, the gamble mark) slides in quarters, which is all the game can draw a box at. Every colour starts at 100% and looks as it did, except the gamble mark, which starts at 25%, as faint as the game draws the back of an item's slot. Only Glide (D2GL) draws a line see-through: under the game's other renderers a line is drawn solid whatever its opacity, and a colour's swatch, the monster X and a marker drawn as nothing but its outline are drawn at the nearest quarter.
* The colour picker no longer takes a colour the moment it is clicked. Click a colour and set its opacity, then `Done` (or `Enter`) keeps them, and `Cancel`, a right click or `Escape` leaves the colour as it was.
* A rule, a group, a tier or a name part in the Forge is removed with the cross at the end of its row while it is the one picked, or with `Delete`. A dialog that names it asks first, with `Remove` and `Cancel`. Removing a group says how many rules go with it, and removing a tier says how many rules keep its look as their own. A Forge file that cannot be saved is said in a red banner across the top of every tab, in place of the footer.
* The Forge's editors line up: a colour's name starts where a tick box's does (in the Settings window too), and the dropdowns down a rule's look are one width. A part of the `Items` tab with nothing in it says how to fill it in the middle of the editor.
* The text in a text box is in line with the text in a dropdown beside it.
* A text box shows as much of a long text as it has room for, and no longer runs on past its edge under D2GL's HD text. A box that names several things, such as a `Sum of stats`, always shows the count of those it has no room for.
* A row dragged in a list, in the Forge, the Race window or the Session window's `HUD` tab, stays where it is, dimmed, until you let go of it, and no other row moves out from under the mouse. What you drag is a see-through copy of it, which slides to the width of the list it is over, and a gold line shows where it will land.
* A choice between a few words side by side, such as `Shows` and `Hides` in the Forge, marks each with a radio button, filled in for the one in force.
* `Escape` does one thing a press: in a text box you clicked into or typed in it gives up the caret and shuts the list hanging under the box, and the window stays open for the next press. A search box that only took the caret as its window opened still closes with its window in one press.
* `Tab` stops on a list. With the keyboard on one, the up and down arrows, `Page Up`, `Page Down`, `Home` and `End` move what is selected, and `Enter` or the space bar does what a click on the selected row does.
* A heading that folds away what is under it, in a list or in the Settings window, is marked with an arrow: at the heading while it is folded, and down while it is open, in place of `+` and `-`.
* A right click on an account on the login screen opens a menu where the mouse is: `Edit label`, `Favourite` or `Unfavourite`, and `Forget`. `Edit label` puts the caret straight in the label box, and `Forget` asks in a dialog that names the account, in place of a second click on `Forget?`. `Save this account` and `Done` are buttons at the foot of the panel.
* A menu's rows can be walked with the up and down arrows and picked with `Enter` or the space bar, and a right click anywhere else shuts a menu or an open dropdown list as a left click does.
* Deleting a route in the Race window asks in a dialog that names the route, with `Delete` and `Cancel`, in place of a second click on `Delete?`. `Enter` deletes and `Escape` backs out.
* An account in use by another client is marked `in use` on a small badge after its name.
* A switch's knob and the gold mark under a tab slide into place. `Window animations` on the Interface page, on by default, turns that off.
* BH's windows and everything in them are drawn flat, the same in a game and on the login screen: a black panel edged in grey in place of the game's ornate frame, a title bar a shade lighter, and controls that light up under the mouse and darken while pressed. A ticked box is filled in gold with the tick in it, a dropdown carries an arrow, a slider is filled in gold up to its thumb, and the row chosen in a list has a gold edge. A text box is edged in gold while you type in it. Text that only names something is silver, and gold is kept for what can be clicked.
* A window has a close button at the end of its title bar, which collapses it as a right click on the title bar still does. A collapsed window says how to open and move it in a tooltip under the mouse, in place of lines in chat.
* With a BH window in front, `Tab` and `Shift+Tab` move the keyboard between its controls, and the one it is on is edged in gold. `Enter` or the space bar clicks that control, the up and down arrows change a dropdown, and the left and right arrows move a slider or turn a strip of tabs. `Ctrl+Tab` and `Ctrl+Shift+Tab` turn between a window's panels, which `Tab` on its own used to do.
* `Escape` shuts an open dropdown list or the colour picker and leaves the window it was opened from open. Press it again to close the window.
* A button, a switch or a key binding lying under another BH window, an open dropdown list or the colour picker no longer lights up as the mouse passes over it.
* Add an `Items` tab to the Forge, where you make item filter rules without editing a file. A rule says which items it is for (item codes or kinds, quality, ethereal, sockets, item level, and anything else `BH.cfg` can ask, typed as `BH.cfg` writes it) and either hides them or shows them. A shown item takes its look from a tier: what it is called, how it is marked on the map (the same icon, size, colours, border and line the other tabs offer), the colour it is announced in, its ping level and whether the run tracker counts it. A rule can set any of those for itself in place of its tier's. Six tiers, `T1` to `T6`, are there to start with, styled as the shipped filter styles them, and can be changed, added to and removed. Under the editor is the item as the game would name it, beside its marker as the map would draw it.
* Forge item rules are tried before the filter source's. An item a Forge rule matches is shown or hidden by that rule alone, and every other item is left to the filter source exactly as before, so rules can be moved across a few at a time. A new rule starts switched off, and with no rules nothing changes. `Use Forge item rules` on the Items page, on by default, turns them all off at once. The rules are kept in `BH\forge-items.json`, beside `BH\forge-markers.json`.
* The `Items` tab is in three parts, chosen over its list: `Rules`, `Tiers` and `Names`. Rules are kept in named groups, each of which can be switched off whole. Drag a rule, a group, a tier or a name part by the handle at the start of its row, which shows while you point at the row, to put it somewhere else, a rule into another group as well, or move the one picked with `Ctrl` and the up and down arrows. `Names` holds the name parts, which are what a `%CONTINUE%` line is in `BH.cfg`: each colours an item's name, writes before it, writes after it, goes around it or replaces it, and the label of the rule that shows the item then goes round the result. The ones BH starts with are the shipped filter's: quality colours, `Eth`, the socket count, and the short names for gems, potions and scrolls.
* `Import` on the `Rules` and `Names` parts brings lines of a `BH.cfg` filter into the Forge: paste in as many lines as you like, or the whole file, or choose `Filter file` to read `BH.cfg` or one of the `filters` folder's in full. Each line is listed before anything is added, with its line number, the name it takes from the comment at its end or over it, its condition and what it becomes: a rule, in the tier that styles as the line does where there is one, or a name part for a line ending in `%CONTINUE%` or one that only adds a description, including a line that writes on both sides of the name. A line already in the Forge, the same as an earlier line or that the Forge cannot read is listed with why and left out, and any other has a tick box that takes it in or leaves it out. Click a line, or move to it with the arrow keys, to see it in full under the list: the line as it is written, what it matches, what it becomes, how it looks in game, and what is wrong with one that has an error. Only the box, or the space bar, changes whether a line is taken. `Show` narrows the list to the lines that are new, already in the Forge or have errors, and says how many of each there are. A sentence over the list says what will be added and what is left out, and the footer's `Confirm` adds it. Lines under a `#region` heading go into a group named after it, one group for each region in order; other lines go into the group you choose under `Into`, or a new one. What comes in is switched on unless you turn `Switched on` off. Lines commented out with `//` are left out unless you tick `Include lines commented out`, and come in switched off.
* Add a `Tester` part to the `Items` tab, which shows what your filter makes of many items at a glance: a line to each, with its marker as the map draws it and its label as it lies on the ground, at the filter level and ping level you have set. It comes with the high runes, the best uniques and sets and the best bases, unidentified as they drop. `+ Item` adds one of your own, which is kept with your rules and stands first. Each section folds away under its heading. Click an item to see who decides about it: the Forge rule that claims it, with its tier and the name parts done to its name, or the line of the filter file that has the last say, written out whole with the file's name and the line's number, and the ping level its marker needs where yours keeps it off the map. `Go to the rule` opens the rule that claimed it, and `Copy to your items` makes a preset yours to change. `Item last pointed at` says the same of an item in an inventory, a stash or a shop.
* The preview under a rule, a tier or a name part on the Forge's `Items` tab, and under an item picked in the `Tester`, is one row beside `In game`, drawn as the tester draws each of its items: the marker on a patch of the map on the left and the label as it lies on the ground on the right. It takes less room than the two boxes it replaces, so more of the editor shows above it. A label of several lines is stacked as the game stacks it, the first line lowest, in the preview and in the tester, and its row grows to hold them. What a rule's `Description` adds to the item's properties is no longer shown in the preview. The item a rule is previewed on is named as the game names it, so a label of `%NAME%` reads `Ring` rather than `ring`, and `Small Charm` rather than `Charm Small`.
* A tier in the Forge's `Items` tab can be given a sound, picked from a list of the game's own (rune, gem, ring, level up, quest done and others) and tried with `Play`. A rule makes its tier's sound or one of its own. The sound is made once as an item first drops, only for an item at or under the ping level, and when several drop at once only the sound of the best tier among them is made. Nothing is heard until `Drop sounds` on the Items page is turned on: it is off by default, which a line under `Sound` says while one is picked.
* Items are picked by name in the Forge's `Items` tab. An `Items` row of a rule, a name part or the tester opens a list of every item and every kind of item (`Swords`, `Any armor`, `Polearms`) that narrows as you type, with a tick box for each. The row then reads as the names picked, and a rule with no name of its own is listed by what it asks in the same words, such as `Unique Thresher, Ring, ethereal, 4 sockets`. A code still finds its item for anyone who knows it.
* The `Rune` and `Gem grade` rows of a Forge item rule are picked by name from dropdowns, `El` to `Zod` and `Chipped` to `Perfect`, in place of numbers typed in boxes. Picking one end past the other brings the other end along, so the range never runs backwards. A range that does, such as `Sockets` 4 to 2 typed in or pasted from `BH.cfg`, has its row's name in red, and the status line under the rule says `Matches nothing: Sockets 4 to 2 runs backwards`. A rule with no name of its own is listed in the same words, such as `Rune Vex to Lo`. A number past the last rune or gem grade, which no item has, is kept as a stat row as it was written.
* What a rule matches is set almost wholly from its rows. Beside items, quality, ethereal, sockets and item level it has rows for items to leave out, the base's grade, identified, runeword, superior or inferior, rune, gem grade and type, the game (expansion or classic), filter level, character level and difficulty. A stat's row asks a number of a stat picked by name, such as `Faster cast rate` at least 20 or `Lightning Sentry` at least 3, with skills, skill tabs and classes picked by name and several stats added together as a `Sum of stats`. All but a handful of the shipped filter's rules can be made this way, and a `Written` row is there for the rest.
* The Forge's Items tab turns between `Rules`, `Tiers`, `Names` and `Tester` with tabs in place of words to click: the one showing stands on a band with a gold line under it, and the rest light up under the mouse.
* A rule, a group and a name part in the Forge's Items tab are switched on and off with a switch beside their name: filled gold with `On` beside it, or empty with `Off`. The space bar does the same for the one picked in the list. The name of one that is off is dimmed, and so is a rule in a group that is off, which keeps what it is set to for when the group is on again. A rule that is on in a group that is off says so in a warning under its name.
* Clicking in a text box puts the caret where you clicked, instead of leaving it where it was, and dragging selects the text between where you pressed and where the mouse is. Hold the drag past either end of the box to bring more of a long text into view. A box that selects its text when you click into it, as the search boxes do, still does so on the first click; click or drag again to place the caret or select part of it.
* Selected text in a text box is shown on a dark blue block, instead of being recoloured. The left or right arrow on its own now lets a selection go and leaves the caret at that end of it.
* Add a `Monsters` tab to the Forge, where you style how monsters are marked on the map. Each rank (normal, minion, champion and boss) has a marker of its own, with the same icon, size, colours, border and line as the `Clickables` tab offers. Under them is a list of rules: each one names the monsters it is for, picked by name from a searchable list of monsters and super uniques, and can also ask for a rank, a difficulty, a modifier such as `Cursed` or a Conviction aura, and a monster level range, with any difficulty and any level matching until you set one. The ubers are listed apart from the act bosses the game names them after, as `Diablo Clone`, `Pandemonium Diablo`, `Uber Duriel`, `Uber Izual`, `Uber Mephisto`, `Uber Baal` and `Lilith`; type `uber` to find them all. A rule changes the icon, the line or both, and leaves the rest as it found it; choose `None` for the icon to hide what it matches. Rules apply from the top down and add up, so one can set the icon and another the line; where two set the same thing the lower one wins. Drag a rule by the handle at the start of its row, which shows while you point at the row, to reorder them, or move the one picked with `Ctrl` and the up and down arrows. Point at the `Rules` heading for a reminder.
* The monster settings in `BH_settings.cfg` (`Monster Color`, `Monster Line`, `Monster Hide`, `Super Unique Color`, `Enhancement Color` and `Aura Color`) now only start the Forge off: they show up as its rank colours and rules, monsters that shared a colour gathered into one rule, and mark monsters exactly as before until you change something there. Once you do, the Forge's own `BH\forge-markers.json` is what counts, and the lines can be deleted from `BH_settings.cfg`. The Cow King's herd, which BH has always marked in a colour of its own, is now an ordinary rule that can be restyled or removed, and `Cow King's herd` can be picked for a rule like any monster. The four monster colours have moved from the Map tab to the Forge.
* Add a session tracker, on the Session page, on by default. It follows a whole sitting on a character across games: time since the session started, time spent in games, experience gained and lost, experience per second over the session and over the last minute, levels gained, deaths, the monsters that died around you and the drops your item filter pinged. Its figures are new automap variables (`%SESSIONTIME%`, `%SESSIONPLAYTIME%`, `%SESSIONXPGAINED%`, `%SESSIONXPPERSEC%`, `%RECENTXPPERSEC%`, `%SESSIONLEVELS%`, `%SESSIONDEATHS%`, `%SESSIONKILLS%`, `%SESSIONDROPS%`), and each session is written as it happens to a file of its own in `BH\sessions`. The run tracker, its variables and its CSV file are unchanged.
* Add the race timer, a tool of its own beside the session tracker, on the Race page. A run is timed against a route, and BH marks each split as the game reaches it: an act boss dying, a quest done, an item picked up, an area entered or a level reached. The Race window is where a route is picked and a run started and stopped, and `.run start`, `stop`, `split`, `undo` and `skip`, or a hotkey for each, do the same from anywhere. `.route` picks the route from chat. Tick `Start with a new character` and one starts by itself. BH comes with routes for the five act bosses of Normal, the bosses through Hell, a Normal run's milestones, a single act, and every quest with the Cow King and level 40. Each split is shown ahead of or behind your best finished run on that route, with your fastest stretches in gold, the sum of them, and the best time still possible. Bests are kept in `BH\race-bests.json` for each route, class and softcore or hardcore, and `Time runs by` times them in game time or real time. Routes are in `BH\race-routes.json`, to change or add to. `%RUNTIME%` and `%RUNSPLIT%` are new automap variables.
* Add the race HUD, drawn at the right of the screen while a run is being timed and for a minute after one is finished: the route and its splits against your best, or one line of the split the run is on. Like the session HUD it takes no clicks: `Move HUD` in the Race window, `.race hud move` or a hotkey places it, and `.race hud splits` or `.race hud line` changes its view. Its text size, colors, background and border are set under `Race HUD`, apart from the session HUD's, and how far ahead or behind you are keeps its own colors.
* Add the session HUD, on by default with the session tracker: the session's clock, the game's number and time, and experience per second, drawn over the game at the top of the screen. `HUD layout` picks one line, a compact view with two figures to a row, or a full one with a figure to a row and its name in full. The `HUD` tab of the Session window picks which figures each of the three shows and in what order, by dragging them, from 48: the times, the game's number, name and players, the area and its level, the experience rates and gain, how far through the level you are and how long and how many games the rest takes, kills, champion kills and unique kills with each per minute and per second, over the session and over the game, what the last game came to, deaths, drops, the time of day and ping. `Text size`, `Label color`, `Number color`, `Background opacity`, `Background color` and `Border color` set how it is drawn, the border as see-through as the background, on the same tab beside a preview and in the settings. The HUD takes no clicks, so it cannot be moved or changed by accident: click `Move HUD` on that tab, type `.hud move` or bind `Move HUD` to drag it anywhere and step through its views with the mouse wheel, and `.hud line`, `.hud compact` or `.hud full` (or bind `Next HUD layout`) to change view. It keeps to the corner or edge you put it nearest, and is not drawn under the game's own panels.
* The experience meter and the lines on the automap have the same `Text size`, `Text color`, `Background opacity`, `Background color` and `Border color` settings, under `Experience meter` on the Screen page and `Automap text` on the Automap page. The automap's are used once `Customize automap text` over them is ticked. Both look as they did until you change them, and a color code in an automap line still wins over the color you pick. `Background opacity` under `Character stats` on the Screen page makes the character stats panel see-through. A setting that picks a color shows each one in itself.
* With `Customize automap text` on, and D2GL's minimap and HD text, the lines on the automap are drawn in the size, color and background you set, in the small capitals of D2GL's clock, or in the game's own font with `Match the D2GL minimap font` turned off. They stand under the clock, and while the automap is closed they are under the minimap, or over it with D2GL's `Text over map`. With it off, as it is to start with, D2GL draws them as it always has: in one size of its own, with the first line beside the clock.
* Add the Session window, opened with `.session` or a hotkey set on the Session page. The session you are playing and the ones before it are listed on the left, and the one picked is shown on the right. Its `Overview` tab gives the session's times, games, deaths, kills, drops, experience gained and lost, experience per second over the session and over the last minute and five, and how long the next level is at that rate. Its `Games` tab lists every game under its kind of run (`baal-12` and `baal-13` are both `baal`) with its length, experience and rate, and what a run's finished games average. Its `Kills` tab lists the areas you fought in with what died there, the time spent and the experience earned, the kinds of monster killed, and every unique monster, super unique and act boss with when and where it died. Its `Drops` tab lists every drop your item filter pinged, in the colour it was announced in, with when and where it fell. The search box filters the tab you are on. The `New session` button, `.session new` or a hotkey starts a new session.
* List past sessions in the Session window: every session there is a file of, newest first, with when it began and the character. Click one, or walk to it with the arrow keys, to look through it in the same tabs, and click `This session` to go back. The box over the list narrows it by character or date. `Past sessions`, under the list, and `Past sessions to keep` in the settings are how many are kept: the latest 25 to 1,000, `Unlimited`, or `None` to save no more of them. It is the latest 200 unless you change it, and under it is how many there are. Past that number the oldest are deleted as a new session starts.
* Add the Race window, opened with `.race` or a hotkey set on the Race page. It is one screen, laid out as the Forge is: the routes on the left, and the one clicked on the right, its splits over `Stop` and `Start`. While a run is going those are the run's, split by split against your best; otherwise they are the route's times to beat, with the runs that are over under them. The route clicked is the one runs are timed on. `New`, `Copy` and `Edit` swap the screen for the route's own until `Done`: its name in a box to type over, its splits, and beside them the splits there are to add (every act boss, quest and quest item, the Cow King and all quests done, in each difficulty, or type `level 24` in the box over them for a level). Drag a split to reorder the route, to add one or to take one out, so routes are made and changed without editing `BH\race-routes.json`. `Cancel`, beside `Done` for a route made with `New` or `Copy`, takes the route out again. A best time now belongs to the splits it was run on, so a route whose splits have changed starts its bests over instead of being compared with times from another route.
* The Codex shows the item you point at in a pane on the right of the window, instead of in a tooltip that could cover the list. A long description scrolls with the mouse wheel. Narrow the window and the tooltip comes back.
* The keyboard now goes only to the window with focus, and to the game when none has it, so a window left open while you play no longer takes Tab from the automap. Escape still closes every open window.
* Add `Fade inactive windows` on the Interface page, off by default. BH's windows now stay solid when they do not have focus; turn this on to have them go see-through as they did before.
* Fix choosing a stat for a Codex condition doing nothing but move the list down a row, when the stat clicked lay over the condition below.
* Add `Auto-identify at Cain` under `NPCs` on the Vendors page, off by default. Picks Cain's identify items for you as soon as you talk to him, whenever he offers it.
* Add `Open trade` and `Open gambling` hotkeys under `NPCs` on the Vendors page, unbound by default. With an NPC's menu up, they pick trade (or trade/repair) and gamble. A key only answers while the menu offers its option, and is the game's the rest of the time.
* Add `Faster buying and selling` under `NPCs` on the Vendors page, on by default. Cuts the game's 500 ms wait between buying with a right click or selling to an NPC to 250 ms.
* Add `Shop highlights` on the Vendors page, on by default. Colours the items in an NPC's shop that your item filter would mark on the map, in the colour it would mark them in, and marks the shop tabs that hold one. It follows the filter level and hidden items as the map does. Can also announce the matches in chat, leaving out items whose rule has no drop notification.
* Add gamble marks under `Gambling` on the Vendors page. Press F2 over an item in a gamble window to highlight every item of its base, and its exceptional and elite versions with `Include upgraded bases`. Marks survive a gamble refresh and can be kept between games with `Remember marks`. `Marked bases`, a list of everything a gamble window can offer, picks them without one open: type part of a name to find it.
* Add `Take town portals again sooner` under `Potions and portals` on the Controls page, off by default. Lets you take another town portal half a second after taking one, in place of the game's longer wait.
* Move `Refresh gamble window` under the new `Gambling` heading on the Vendors page.
* Add a refresh button to the gamble window, in the empty slot beside `Close`, drawn in the game's own button art and pressing as the game's buttons do. Hover it for its hotkey. Turn it off with `Show refresh button`.
* Gamble refresh now works at every gambler: Elzix, Alkor and Nihlathak as well as Gheed, Jamella and Anya. It only answers with a gamble window open, so the hotkey no longer turns a trade window or talk menu into one.
* Gamble refresh keeps the gamble window on screen while it refreshes, instead of flickering out to the world and back.
* Gamble refresh now says why it stopped when the NPC is out of reach or does not answer, instead of a bare timeout.
* Fix rare crashes when shift-clicking or ctrl-clicking items to move or identify them while items are being moved.
* Add the Forge, opened with `.forge` or a hotkey set on the Forge page, where you style how things are marked on the map. Its `Clickables` tab styles regular chests, locked chests, super chests, containers and trapped ones, each on its own: the icon (a square, circle, diamond, triangle, star, cross or plus, or the game's own chest icon) and its size, the colours of its fill and border, how wide the border is, and a line to it from your character. Either colour can be left out, with the `No color` cell beside the colour picker's preview. Pick a kind from the list, or with the arrow keys, and the preview shows it as the map draws it; what it covers is said under its settings.
* The Forge keeps its styles in `BH\forge-markers.json`, holding only the markers you have changed. If the file has an error, the Forge says where and leaves the file alone until it is fixed.
* Chests and containers are now told apart on the map: locked chests, trapped chests and containers (including exploding barrels), and super chests. Every kind looks as chests always have until you restyle it. Urns, jars and baskets are now marked as well.
* Add a `Thin cross` icon to the Forge's `Clickables`, `Monsters` and `Items` tabs: an X a pixel thick lying along the map's isometric grid, 5 pixels across and 3 down at size 1, for marking things without the bulk of the `Cross`.
* Super chests in Lower Kurast are marked with the game's own super chest icon and the line `LK Chest Lines` drew, which carries over as the super chest line's colour. The marker shows before the chest's room has loaded, moves onto the chest once it has, and goes away for the rest of the game once the chest is opened. Set `Marked in` to `Every area` to mark the super chests of other areas, and their sparkly chests, too.
* Various UI/UX improvements to BH's windows: they stay solid without focus, and dropdown lists, the colour picker, scrollbars, sliders, selection bands and frames are tidied up, with several misdirected clicks fixed.
* The band behind the row under the mouse, or the row chosen, in a list or a dropdown sits evenly around the row's text with D2GL's HD text on, instead of hanging below it.
* An item's stat ranges count what its sockets and its base add to the same stat. Call to Arms shows `[250 - 290]` beside its enhanced damage, counting the 50% its Ohm gives; a runeword on a superior base counts the base's enhanced damage or defense; and a unique or a rare counts the jewels, runes and gems in its sockets. A stat that only what is socketed gives no longer shows a range.
* A superior item shows the range of its superior bonuses: `[5 - 15]` beside its enhanced damage or enhanced defense, `[1 - 3]` beside its attack rating and `[10 - 15]` beside its maximum durability, plus whatever its sockets add.
* An item's stat ranges cover its class skills and skill tabs. Death's Web shows `[1 - 2]` beside its Poison and Bone Skills, Eschuta's Temper `[1 - 3]` beside its Sorceress Skill Levels, and Templar's Might `[1 - 2]` beside its Offensive Auras, as do magic items with those bonuses. An item with more than one skill tab, such as Darkforge Spawn, shows each tab's own range.
* Identifying, dropping or taking off a Sorceress orb with `+1 to Teleport (Sorceress Only)` no longer takes away the Teleport your Enigma gives you, which left its hotkey doing nothing until you put Enigma on again. This holds for any skill one item gives you as an oskill while another adds to it, as the game's server already has it.

# Release Notes for 1.10.1 (2026-10-04)
* Add stat filter conditions to the codex.
* Add `Hide redundant gold piles` toggle in the Filter tab, off by default. Hides gold on the ground while you are already carrying the max gold for your level. Doesn't apply in town.
* Add `Show active area range` on the Map tab, off by default. A dashed line on the map that marks the edge of the area around you that the game is sending monsters, missiles and items for.
* BH now applies its existing patches once at startup, rather than applying and undoing them on every game join and exit.
* Fix certain settings not applying immediately when changed from the in-game menu.
* Fix crash on reloading the item filter when the filter file contained `SkillsList` or `TabSkillList` lines.
* Fix the codex reading a bonus to a random class as an Amazon one. The Hellfire Torch now reads `+3 to Random Class Skill Levels` rather than `+0-6 to Amazon Skill Levels`.
* Fix rare access violation crash on game create/join. Turns this crash into a momentary freeze that recovers. If you encounter this and keep getting the freeze, try waiting ~1 minute before retrying the create/join, then it should return to normal.
* Add `Quick save and exit`, `Fail to join after` and `Hold fail to join for` toggles on the lobby tab, on by default. They are there so that a client that is crashing during client-server connection brokering can be tested without those patches enabled.

# Release Notes for 1.10.0 (2026-09-12)
* Reworks the settings UI. Every setting is now searchable by name. The window is resizable and escape closes it.
* Adds a `Display` tab to the settings UI.
* Renames the `Item` tab to `Filter`
* Renames the `Interaction` tab to `Input`
* The stash export is now reachable from the settings UI, under `Stash export` on the Input tab
* Adds Account Manager, a panel drawn on the login screen listing the accounts you have saved.
  * Add a new entry by entering your details as you normally would and then click 'Save new password'.
  * Click an existing entry to automatically log in; right click one to label it, favourite it or forget it.
  * Favourites sit above the rest, and a label groups the accounts under it.
  * Labelled `Account manager` on the Lobby tab of the settings UI.
  * Accounts are kept in `BH_accounts.json` beside the settings, and the passwords in it are stored as typed, in plain text.
  * This is not a secure password manager, it's a convenience feature.
* Adds in-game active filter switching.
  * `BH (default)` is `BH.cfg`; every other option is a `.cfg` in the `filters` folder in the install directory, named by its file name.
  * Chosen as `Filter source` on the Filter tab of the settings UI, and applied without a restart.
* Add the Codex, an in-game reference window based on the game files.
  * Open it with numpad 9 or `.codex`. Change or disable the binding in settings.
  * Searchable tabs for runewords, unique items, set items, Horadric Cube recipes and item bases, each reached directly by typing `.rw <search>`, `.uni <search>`, `.set <search>`, `.cube <search>` and `.base <search>` in the game chat.
  * See [Codex](docs/Codex.md).
* Add `.help`, also reached as `.commands`, listing every chat command BH answers. See [Chat Commands](docs/Chat-Commands.md).
* Add `AREALVL` and `AREAID` filter conditions. See [Area ids and area levels](docs/Advanced-Item-Display.md#area-ids-and-area-levels).
* Rename the `Smart Scrolls` option to `Hide Redundant Scrolls`. Scrolls on the ground are hidden when every tome you carry is above the threshold, or when you carry no tome that takes them.
* Add `Scroll Visibility Threshold` option so ground scrolls can stay hidden until a tome drops to the chosen quantity. Editable from the Filter tab of the settings UI.
* Remove the legacy item name options `Alt Item Style`, `Color Mod`, `Shorten Item Names`, `Show Ethereal`, `Show Sockets` and `Show Rune Numbers`. Item names are now customised only through [Advanced Item Display](docs/Advanced-Item-Display.md); with it off, items are named as the game names them. Configs that set these keys need no change - the keys are ignored. Use the packaged filter (or write your own) instead.
* Add `Fail To Join`, tuning how long the client waits for a game to open before deeming it a failure to join. Editable from the Lobby tab of the settings UI.
* Add `Join Notice`, tuning how long the failed to join notice stays on screen. Editable from the Lobby tab of the settings UI.
* Make item filtering always ordered. Whether a hide rule (a blank label) hides an item depends on whether it was the first matching rule. A rule ending in `%CONTINUE%` decorates an item rather than settling it, so it does not protect the item from a subsequent hide rule. See [Advanced Item Display](docs/Advanced-Item-Display.md#rule-order-decides-what-is-hidden).
* Add `Show Experience Range`, a ring around your player icon showing how close you have to be to a monster's death to gain experience from it.
* Fix an item display rule marked `%NOTIFY-dead%` still announcing the item in chat when a later rule also matched it. The rule that draws the item on the automap now also decides whether it is announced, as it already did for everything else.
* Fix item display rules using `CLVL` or `CRAFTALVL` keeping the answer they gave before you levelled up. Items already seen were judged again only on rejoining the game; they are now judged again when your level changes.
* Fix Save and Exit freezing the client for several seconds, worst in large or graphically varied levels such as Halls of Vaught and Pit Level 2. (Fixed for 1.13c only)
  * The game capped its background archive reads at 256KB/s, and leaving a game waits on every read still outstanding, so the exit was paced by that cap rather than by any work.
  * Just think about all that time you spent waiting for the game to exit at Nihl, and your CPU was literally being instructed to sleep.
* Fix BH windows not staying where you put them when multiple were on screen.
* Fix BH windows swallowing mouse clicks in menus and lobby under certain circumstances.
* Releases now ship a single archive holding `BH.dll`, `BH.cfg`, `BH_settings.cfg`, `buffs.mpq` and installation instructions, instead of loose files. Release notes are the changelog entry for the version plus the install steps, rather than the commit log. See [Installation](docs/Installation.md).
* Feedback is always welcome. If something in this release reads wrong, behaves wrong or is missing an option you relied on, say so and it can be fixed.

# Release Notes for 1.9.11g (2026-08-19)
* Add `Monster Curses` option (`BH_settings.cfg`, default `True, None`) to mark
  elite packs carrying the Cursed modifier with a purple `C` on the automap,
  alongside the existing enchantment letters.
* Add `AMAZON`, `SORCERESS`, `NECROMANCER`, `PALADIN`, `BARBARIAN`, `DRUID` and
  `ASSASSIN` item filter conditions, matching the class of the character you are
  playing, so one config can behave differently per class.
* Clarify in the docs that `XP`, `CLASSIC` and `CRAFTALVL` describe the character
  you are playing rather than whoever is holding the item.

# Release Notes for 1.9.11f (2026-08-19)
* Add `USEDSOCK` item filter condition and the `%USEDSOCKETS%` variable, exposing
  the filled-socket count so filters can match socketed items separately from
  completed runewords.
* Add `Ordered Item Filtering` option (`BH_settings.cfg`, default `False`).
  When enabled, hide rules (blank labels) and their exceptions are evaluated in
  config order, instead of any whitelist rule anywhere in `BH.cfg` overriding a
  hide rule regardless of position. This allows a single catch-all near the top
  of the file to hide a whole category. Note that with it enabled a broad hide
  rule high in the file silently suppresses everything below it — see
  [Advanced Item Display](docs/Advanced-Item-Display.md#rule-order-decides-what-is-hidden).
* Add `Smart Scrolls` option (`BH_settings.cfg`, default `False, None`) to
  dynamically hide ground scrolls when your tomes are full.

# Release Notes for 1.9.11e (2026-08-06)
* Hotkeys are now restricted to in-game with the chat box closed, so they no
  longer fire while typing.
* Packaging config files updated for the 1.9.11 feature set.

# Release Notes for 1.9.11d (2026-08-05)
* Show the next Faster Cast Rate and Faster Hit Recovery breakpoint on the
  character stats screen.
* Add default game name, password and description to the config:
  `Default Game Name`, `Default Password`, `Default Description`.

# Release Notes for 1.9.11c (2026-08-02)
* Add configurable automap overlay offset, correcting the hardcoded automap
  centering constants. The native terrain and BH icons are shifted together.
  Resolution specific, 1.13c only, defaults to `0` (vanilla behaviour).
  ```
  Automap Offset X: -36
  Automap Offset Y: -4
  ```

# Release Notes for 1.9.11b (2026-07-31)
* Gamble refresh now also supports Anya (in addition to Gheed and Jamella).
* Restore the ctrl+r reload config hotkey, now with an opt out:
  `Ctrl+R Reload Config: False` in `BH_settings.cfg`.

# Release Notes for 1.9.11a (2026-07-30)
* Add gamble refresh hotkey for Gheed and Jamella. Open the gamble screen and
  press the hotkey to close and reopen the interface.
  `Gamble Refresh: True, VK_F5` in `BH_settings.cfg`, also configurable in the
  BH settings pane.
* The reload config hotkey is no longer hard coded.
* Fix experience display precision.
* Add a release workflow; update the build workflow's upload-artifact action.

# Release Notes for 1.9.11 (2025-11-21)
* Removed the Stash Export module. Stash exporting and its Mustache templates
  are no longer available.

# Release Notes for 1.9.10
## New features
### Run tracking and statistics
* Record every run to a file in `<diablo>/data`, with game date/time, current
  level, run length and the items that dropped. Configured with the
  `Run Details[...]` lines in `BH_settings.cfg`; disabled by default.
  * Items dropped in town are not tracked, and `%notrack%` on an ItemDisplay
    line excludes that item.
  * Duplicate drops are suppressed, and you are warned if the file is locked by
    Excel or another process.
  * Add `Run Details Ping Level` to control which drops are recorded.
* Add kill counters and kill rate statistics, available on the automap and in
  the run tracker: `%TOTALKILLED%`, `%UNIQUEKILLED%`, `%CHAMPKILLED%`, their
  `...KILLSPERMIN` / `...KILLSPERSEC` rates, and the `LAST` variants for the
  previous game. Summons, traps and similar units are excluded from the count.
* Add experience and pacing variables: `%GAMESTOLVL%` (estimated games to level,
  cleared when switching characters), `%LASTGAMETIME%`, `%LASTXPPERCENTGAINED%`
  and `%LASTXPPERSEC%`.
* Add average player count.
* Show run stats when entering a game; fix the endgame timer.

### Maphack and UI
* Show the area level on the automap with `%AREALEVEL%`.
* Automatically show the automap on game join.
* Show quest bug status on the automap (only once the quest is complete), and
  add Andariel/Duriel bug flags.
* Add `Quest Drop Warning` for the Mephisto/Diablo/Baal quest drops, centered on
  screen. Skill/buff warnings no longer overlap when several expire at once.
* Add `Skip NPC Quest Messages` (1.13c and 1.13d).
* Add an in-lobby ad blocker.
* Fix the UI sometimes being drawn off screen, and add a toggle to hide it.
* Allow custom colors for enhancements and auras.
* Make the stat range color configurable (`Stat Range Color`).
* Add `Use Rejuv Potion` hotkey.
* Fix lobby error `6FF61787` when the PC sleeps.

### Item display and filtering
* Add `Always Show Items` (default `True, VK_L`) to permanently show items on
  the ground, and `Alt Item Style`, which shows more items while holding alt.
* Add `%BASENAME%` to display an item's base type name.
* Add `XP` and `CLASSIC` filter options.
* Add partial stat matching.
* `COUNT` arguments accept a vertical pipe as a space substitute, allowing
  complex expressions inside them.
* Set and unique ids now support 4 digits, and ids are matched more strictly.
* `ItemConfig` conditions match more strictly; condition groups can be wrapped
  in parens, and bad tokens are reported instead of silently ignored.
* iLvl display changes.
* Add config groups (work in progress).

### Item mover
* The item mover now uses the in-game structures rather than screen
  coordinates, and right/left click coordinates are unsigned.

## Bug fixes
* Remove the StormLib.dll dependency.
* Fix the `D2COMMON_GetLevel` ordinal for 1.13d.
* Fix a null pointer access in `InitializeMPQData`, and stop nesting the
  `weapons` and `misc` loops inside the `armor` loop.
* Don't depend on global initialization order when creating patches.
* Remove patches in a loop, fixing monsters that could not be un-targeted while
  holding alt.
* Attempted fix for a chat colors crash.
* Fix a conviction check, the classic condition, and buff icon positioning.
* Correct a 1.13d offset; fix the quest warning.
* Remove the stray character that some editors choke on, and fix color codes
  mangled by the GitHub web editor.

## Build
* Move to Visual Studio 2019 and C++17.
* Include the commit SHA in the build version.
* Add GitHub Actions workflows to build pull requests (artifacts expire after
  90 days) and to run manual builds.

# Release Notes for 1.9.9
* Add new text replacement colors for glide (with default non-glide colors)
  * coral (red), sage (green), teal (blue), light_gray (gray)
* Split BH config into settings (`BH_settings.cfg`) and advanced item display (`BH.cfg`)
* Color super uniques a specific color much like what already exists for `Monster Color[733]`
  * e.g. `Super Unique Color[3]:     0x0A` to color Rakanishu red on map.
* Adds support for a configurable item description field (in the same location of required level, durability, etc.). The description goes in curly braces `{}` on the 'rename' side of an ItemDisplay line. [more info](docs/Advanced-Item-Display.md#item-descriptions-as-of-bh-199)
* The item level and affix level can now be displayed as part of the item's properties (like required level, durability, etc.). To enable this, "Advanced Item Display" and "Show iLvl" must be on.
* Add support for up to 'gs9' display in game list
* Add filter and ping levels. [more info](docs/Advanced-Item-Display.md#in-game-item-filter-modes-as-of-bh-199)

# Release Notes for 1.9.8
## Bug fixes
* `BOW` and `SCEPTER` item groups now work correctly
* `UI.ini` file frequent file write issue fixed
* Fixed an issue where the ebug tag was applied to eth items that spawned with ED.
* Fixed issue where multiple parties were formed upon game creation. [more info](https://github.com/planqi/slashdiablo-maphack/pull/44)
* Require `%CONTINUE%` to be used to continue processing map commands from different lines. This makes the map commands behave identically to the name commands. Before, all matching `%MAP%` commands were applied regardless of `%CONTINUE%`, so the last matching one would be shown (last one drawn). [more info](https://github.com/planqi/slashdiablo-maphack/pull/42)

## Optimization
* Item name lookup code efficiency improved.
* Item names are cached, so that the lookup code does not need to constantly execute.
* Item map box colors are cached, ditto ^^

## New features
* Added support for filtering on charged skills. Use the `CHSK` keyword. For example, to find level 2 lower resist wands, use `WAND MAG CHSK91>1` as the filter criteria. The skill index is the same as that used for individual skill bonuses. [more info](https://github.com/planqi/slashdiablo-maphack/pull/33)
* Add support for filters based on item quality level. Use the `QLVL` keyword. For example, `SIN QLVL>40` would select all katars capable of spawning staffmods.
* Added `CRAFT` keyword for selecting crafted items. This works similar to `UNI`, `SET`, etc.
* Add option to remove FPS limit in single player
* Add support for 'gs5' display in game list

# Release Notes for 1.9.7
* Add scrollbar when there are more than 8 characters on a realm account
* Support displaying classic stat ranges
* Open mpq in readonly mode instead of making a copy (faster load time)
* Add option to see game difficulty and server in game list

# Release Notes for 1.9.6
* Fix cpu-overutilization toggle issue

# Release Notes for 1.9.5
* add autofill game description option
* add game creation config items to bh settings in game
* make patch for cpu-overutilization optional

# Release Notes for 1.9.4
* Fix connecting to a realm with a 1.13d client
* Show messagebox if no config found on load
* Fix possible hang when loading game list
* Don't hide items that are on the map when detailed notifications are on
* Set elite flag before exceptional and normal

# Release Notes for 1.9.3
* Add option to use item name/color from BH.cfg when showing the drop notification `Item Detailed Notifications`
* Try to keep items inside columns of a width of two when moving items around
* Add class item specific keywords
  * `BAR` `DRU` `DIN` `NEC` `SIN` `SOR` `ZON`
  * They have the same functionality as `CL1` style selectors
* Add item type specific keywords
  * `BELT` `CHEST` `HELM` `SHIELD` `GLOVES` `BOOTS` `CIRC`
  * `AXE` `MACE` `SWORD` `DAGGER` `THROWING` `JAV` `SPEAR` `POLEARM` `BOW` `XBOW` `STAFF` `WAND` `SCEPTER`
  * They have the same functionality as `WP1` and `EQ1` style selectors
* Fixed `JAV`/`WP6` and `ARMOR` selectors

# Release Notes for 1.9.2
* Add custom notification colors `%notify-1%`
  * The number is the same as 'chat color' and is represented in Hex
  * The item needs to be on the map to send a notification (it won't notify with just the `%notify-xx%` setting)
  * Disable notifications for something on the map with `%notify-dead%`
* Add sell price condition to item filter `PRICE`
* Add `Suppress Invalid Stats` option
* Move minimized settings UI with shift-drag
* Add variable stats display for items
* Add quick TP hotkey
* Add TP tome quantity warning
* Add quick ID ability (shift-leftclick)
* Add MINDMG and MAXDMG to the `+` condition pool

# Release Notes for 1.9.1
* Show game patch version (1.13c or 1.13d) while out of game
* Draw lines to LK superchests
* Show monster enchantments on map
* Added several new keywords to ItemDisplay
  * MAXDUR for enhanced durability percent
  * FRES for fire resistance
  * CRES for cold resistance
  * LRES for lightning resistance
  * PRES for poison resistance
  * Stats can now be combined in a limited pool by adding a + between them:
	* STR, DEX, LIFE, MANA, FRES, LRES, CRES, PRES
	* Example config lines:
	  * `ItemDisplay[EQ5 RARE FRW>10 CRES+LRES+FRES>79]: %PURPLE%o %YELLOW%%NAME%%MAP% // GG Boots`
	  * `ItemDisplay[amu !SET FCR>9 (STR+DEX+LIFE>14 OR CRES+LRES+FRES>29)]: %PURPLE%o %YELLOW%%NAME%%MAP% // GG Amulets`
  * FOOLS for Fool's mod. Used without any operators or numbers
    * Example config line:
	  * `ItemDisplay[WEAPON RARE FOOLS ED>199 IAS>10]: %RED%o %YELLOW%%NAME%%MAP%`
  * GOODSK for + skills of any of the user defined good classes
  * GOODTBSK for + skills tab of any of the user defined good tab skills

* To utilize Good Class/Tab skills add the following to the .cfg
```
SkillsList[0]: 			False		// Amazon
SkillsList[1]: 			True		// Sorceress
SkillsList[2]: 			True		// Necromancer
SkillsList[3]: 			True		// Paladin
SkillsList[4]: 			True		// Barbarian
SkillsList[5]: 			True		// Druid
SkillsList[6]:			True		// Assassin
TabSkillsList[0]:		False		// Amazon Bow
TabSkillsList[1]:		False		// Amazon Passive
TabSkillsList[2]:		True		// Amazon Javelin
TabSkillsList[8]:		True		// Sorceress Fire
TabSkillsList[9]:		True		// Sorceress Lightning
TabSkillsList[10]:		True		// Sorceress Cold
TabSkillsList[16]:		False		// Necromancer Curses
TabSkillsList[17]:		True		// Necromancer Poison & Bone
TabSkillsList[18]:		False		// Necromancer Summoning
TabSkillsList[24]:		True		// Paladin Combat
TabSkillsList[25]:		False		// Paladin Offensive
TabSkillsList[26]:		False		// Paladin Defensive
TabSkillsList[32]:		False		// Barbarian Combat
TabSkillsList[33]:		False		// Barbarian Masteries
TabSkillsList[34]:		True		// Barbarian Warcries
TabSkillsList[40]:		False		// Druid Summoning
TabSkillsList[41]:		False		// Druid Shapeshifting
TabSkillsList[42]:		True		// Druid Elemental
TabSkillsList[48]:		True		// Assassin Traps
TabSkillsList[49]:		False		// Assassin Shadow Disciplines
TabSkillsList[50]:		False		// Assassin Martial Arts
```
* The numbers in braces corresponds to the internal code for the skill so it is important to use this exact list.
* If you do not put this in your config you will not be able to use GOODSK and GOODCLSK, but nothing with break.


# Release Notes for 1.9.0
* Configuration changes in UI are saved on UI close and game
* Add monster resistances and % health missing feature
* Add Chat Colors module to color messages from users:
```
Whisper Color[*chat]: 10
Whisper Color[*trade]: 7

```

# Release Notes for BH Maphack v1.8
* Stash export improvements:
  * Add account name to stash export file name
  * Add rare and crafted item names to stash export
* Map boxes are drawn on top of other things
* Add four possible box sizes to draw on the map
  * Big to small: border, map, dot, px
  * example config line:
    * `ItemDisplay[tsc]: %green%+ %white%TP%map-97%%line-20%%border-20%%dot-0a%%px-33%`
      * the new format is border-xx where the xx is the color code
      * things like `%red%%map%` will still work and won't override a border that is set
  * ![Boxes](readme_gfx/map_boxes.png)
  * ![Color palette](readme_gfx/color_palette.png)
* Support multiple ItemDisplay lines with the same key
* Draw all of an item's map config lines, not just the first
* Add some fancy ItemDisplay magic (see example configs)
* Add ability to reload BH config (default key: numpad 0; hard coded: control r)
* Add ability to draw lines to or hide monsters on map
  * `Monster Hide[149]: // chicken`
  * `Monster Line[479]:      0x9B // shenk`
* Add `DARK_GREEN` as a color
* Other color; add Other Extra
  * This enables places like Black Marsh to have lines to The Hole and The Forgotten Tower
  * Add support for various possible paths at the start of act 3
  * Other Extra is for supporting an extra exit on a level (e.g. Hole Level 1 exit from Black Marsh).
* Remove need for Visual Studio Redistributable
* ItemDisplay conditions can now use `&&` for AND and `||` for OR
* `%replacement_strings%` don't need to be in caps
* Fixed toggle key for xp meter (default: numpad 7)
* Updated stats page
  * Custom stats can be added like: `Stat Screen[red_cooldown]: // reduced cooldown`
* Can be loaded on Diablo start

# Release Notes for BH Maphack v1.7a
- A fork of Underbent's v1.6 by Slayergod13

## Updates to Underbent's v1.6 changes:
- BH.Injector
	- Refactored the injection process so that it no longer executes the core maphack logic inside of the loader lock.
		- This resulted in a minor frame rate increase
		- More importantly it allowed the BH.dll to load the Stormlib.dll for the purpose of reading the MPQ files
	- No longer needs to load Stormlib.dll
	- No longer writes out temporary mpq text files
	- Fixed a bug where opening the injector without any windows open would cause the injector to crash
- BH.dll
	- Now loads the MPQ data inside the maphack
- Item Module
	- Now relies on the data read from the MPQ files within the maphack dll
	
## New Features & Bug Fixes:

### BH Config
- Can now read lines of arbitrary length
- Fixed a bug where lines with a single '/' would be truncated instead of waiting for a double slash "//"

### StashExport
_(this module was removed in 1.9.11)_
- New Module Capable of exporting the current characters inventory in [JSON](http://www.json.org) or custom formats using mustache templates
- Uses the MPQ data to figure out the item information
- Templates can be specified in the BH.cfg using mustache syntax: https://mustache.github.io/mustache.5.html
     - Subset of mustache implemented (and some additions):
          - Literals
               - Support for SOME escape characters added (\r\n\t)
          - Variables
          - Partials
              - Added ability to isolate the child scope to prevent infinite recursion in partials (the context would no longer have access to its parent context)
              - {{>partial}} {{>>isolated-partial}}
          - Sections
               - Inverse
               - Conditional (for truthy values)
               - Iterator (for arrays)
               - And some new additions:
                    - Comparisons:
                         - String Equality: {{#key=value}}
                         - String Inequality: {{#key!value}}
                         - Float Greater: {{#key>value}}
                         - Float Less: {{#key<value}}
                         - String In Set: {{#key$value1|value2|value3}}
                         - String Not In Set: {{#key^value1|value2|value3}}
- Added several data structures to support the StashExport module
	 - JSONObject - Used to contain the item data in a generic fashion, also makes the templating MUCH easier
	 - TableReader/Table - Used to read the txt/tbl files in the data directory, these files are used for parsing the item stats
	 - MustacheTempalte - Used for templating text

#### Features
-  Can identify item quality
-  Can identify which unique/set/runeword the item is
-  Can identify the magix prefix/suffixes
-  Attempts to collapse known aggregate stats (all res) using the aggregate name
-  Will collapse identical items into a single entry with a count (useful for runes and gems)
-  Can exclude stats on items that are fixed so that only the important stats are shown
-  Can get stats for jewels that have been placed into a socketed item

### D2Structs
- Adjusted some structures to better state the purpose of some previously "unknown" or unspecified bytes

### ScreenInfo
- Added display for current/added/rate of gain for experience
	 - BH Toggle: "Experience Meter"
	
### Maphack
- Refactored the rendering pipeline for the automap objects (monsters, items, missiles, etc) so that the frames could be recycled.
	- This allows the system to reuse calculations from previous frames and only store the draw commands.
	- This can result in a large frame rate increase on slower machines
- Added ability to display chests on the automap

### ItemDisplay
- The predicate parser will no longer use exceptions for control flow.
	- The old design was resulting in a large frame rate penalty that has been aleviated
	
## New Configuration Items & Defaults:
```
// Maphack section:
// Toggles whether or not to show chests on the automap
Show Chests:			True, VK_X
// Controls how many frames to recycle the minimap doodads for (higher values save more frames)
Minimap Max Ghost: 20

// Experience Display
Experience Meter:		True, VK_NUMPAD7

// Stash Export
// Mustache Templates
Mustache Default:	stash
Mustache[stats]: {{#defense}}\n\n    >{{defense}} defense{{/defense}}{{#stats}}\n\n    > {{value}}{{#range}} ({{min}}-{{max}}){{/range}} {{^skill}}{{name}}{{/skill}}{{skill}}{{/stats}}
Mustache[header-unique]: {{#quality=Unique}}**{{^name}}{{type}}{{/name}}{{name}}** (L{{iLevel}}){{#sockets}}[{{sockets}}]{{/sockets}}{{/quality}}
Mustache[header-magic]: {{#quality$Magic|Rare}}**{{^name}}{{type}}{{/name}}{{name}}** (L{{iLevel}}){{#sockets}}[{{sockets}}]{{/sockets}}{{/quality}}
Mustache[header-else]: {{#quality^Unique|Magic|Rare}}{{^isRuneword}}{{^name}}{{type}}{{/name}}{{name}}{{/isRuneword}}{{#isRuneword}}**{{runeword}}** {{type}}{{/isRuneword}} (L{{iLevel}}){{#sockets}}[{{sockets}}]{{/sockets}}{{/quality}}
Mustache[header]: {{>header-unique}}{{>header-magic}}{{>header-else}}{{#count}} **x{{count}}**{{/count}}
Mustache[item]: {{>header}}{{>stats}}{{^isRuneword}}{{#socketed}}\n\n  * {{>>item}}{{/socketed}}{{/isRuneword}}\n
Mustache[stash]: {{#this}}* {{>item}}\n\n{{/this}}
```
