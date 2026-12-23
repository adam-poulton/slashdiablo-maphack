Chat Commands
=============

BH answers chat commands typed with a leading dot, in game and in the chat
channel. `.help` lists them.

## Finding them

`.help` prints every command BH answers, with what it takes and what it does,
under a line naming what owns it:

```
BH:
  .help (.commands) - Lists every command BH answers
  .reload - Rereads BH.cfg and BH_settings.cfg from disk
  .save - Writes the current settings to BH_settings.cfg, and what is unsaved in the Forge
Codex:
  .codex <search> - Opens the codex on the tab last in front
  .rw (.runewords) <search> - Opens the Runewords tab
  .uni (.uniques) <search> - Opens the Uniques tab
  .set (.sets) <search> - Opens the Sets tab
  .cube (.recipe, .recipes) <search> - Opens the Recipes tab
  .base (.bases) <search> - Opens the Bases tab
  .affix (.affixes) <search> - Opens the Affixes tab
  .monster (.monsters) <search> - Opens the Monsters tab
  .area (.areas) <search> - Opens the Areas tab
Session:
  .session <new> - Opens the session window
  .hud <view|move> - Changes or moves the HUD
Race:
  .race <hud view|hud move> - Opens the race window
  .run <start|stop|split|undo|skip> - Times a run
  .route <name> - Picks the route runs are timed on
```

A command in brackets is another name for the one in front of it, not a command
of its own, so `.recipe` and `.recipes` both open what `.cube` opens. What
follows in angle brackets is what the command takes after the name, and is always
optional.

The game keeps a command list of its own, which is what it shows when you mistype
one - `commands: .claim`. BH's commands are not in it and cannot (easily) be added to it:
the list, the dispatch and that help text all live inside `D2Client.dll`, with no
table to register against. So BH answers for its own instead, and a command BH
does not recognise is met with a pointer to `.help`.

BH sees every command before the game does, and has no way to ask the game
whether a command is one of its own, so the commands the game answers are named
in BH rather than discovered. `.claim` is the one the game advertises. A realm
that adds more of its own would need adding to `kGameCommands` in
[`BH/Modules/ModuleManager.cpp`](../BH/Modules/ModuleManager.cpp), or typing one
would be answered with a pointer to `.help` on top of the command working
perfectly well.

Commands only print in game. BH's printing goes through the game's chat log,
which does not exist in the chat channel, so `.help` typed there is swallowed
without an answer.

## BH

| Command | Also | What it does |
| --- | --- | --- |
| `.help` | `.commands` | Lists every command BH answers. |
| `.reload` | | Rereads `BH.cfg` and `BH_settings.cfg` from disk. |
| `.save` | | Writes the current settings to `BH_settings.cfg`, and what is unsaved in the Forge to its files. Where that would hide valuable items, the Forge [asks first](Forge.md#if-a-rule-hides-too-much). |

## Codex

The [codex](Codex.md), and each of its tabs. Every one of these takes
an optional search, so `.uni griffon` opens the Uniques tab with `griffon`
already typed in its search box.

| Command | Also | What it does |
| --- | --- | --- |
| `.codex` | | Opens the codex on whichever tab was last in front. |
| `.rw` | `.runewords` | Opens the Runewords tab. |
| `.uni` | `.uniques` | Opens the Uniques tab. |
| `.set` | `.sets` | Opens the Sets tab. |
| `.cube` | `.recipe`, `.recipes` | Opens the Recipes tab. |
| `.base` | `.bases` | Opens the Bases tab. |
| `.affix` | `.affixes` | Opens the Affixes tab. |
| `.monster` | `.monsters` | Opens the Monsters tab. |
| `.area` | `.areas` | Opens the Areas tab. |

## Session

The [session tracker](Session-Tracker.md): its window and its HUD.

| Command | What it does |
| --- | --- |
| `.session` | Opens the session window. |
| `.session new` | Ends the session and starts another from the game you are in. |
| `.hud line`, `.hud compact`, `.hud full` | Sets the HUD's view. |
| `.hud move` | Lets the HUD be dragged to where you want it. Escape when done. |

## Race

The [race timer](Race-Timer.md): its window, its HUD and the run being timed.

| Command | What it does |
| --- | --- |
| `.race` | Opens the race window. |
| `.race hud splits`, `.race hud line` | Sets the race HUD's view. |
| `.race hud move` | Lets the race HUD be dragged to where you want it. Escape when done. |
| `.run start` | Starts timing a run on the route picked. |
| `.run stop` | Gives up the run being timed. |
| `.run split`, `.run undo`, `.run skip` | Marks the split the run is on as reached, takes back the last one reached, or passes over the one it is on. |
| `.route` | Lists the routes. `.route bosses-hell` picks one, by its id or its name. |

## Adding one

A module lists the commands it answers from `GetCommands()`, and reads which one
was typed from `GetInvokedCommand()` while handling the input. Listing them is
what puts them in `.help`; there is nowhere else they are written down, so a
command left off the list is a command nobody can find.

Each entry is a `ChatCommand`, filled in by aggregate initialisation so that a
command reads as a plain description of itself:

```cpp
{ "cube", { "recipe", "recipes" }, "<search>", "Opens the Recipes tab" }
```

The name to print, the other names that reach it, what it takes after the name,
and what it does. Matching searches the name and every alias, so an alias costs
nothing beyond saying that is what it is.

The description shares a line of the chat log with the command, and nothing wraps
it, so keep it to a few words or the game will cut what does not fit.
