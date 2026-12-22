Documentation for slashdiablo-maphack.

These pages live in [`docs/`](https://github.com/adam-poulton/slashdiablo-maphack/tree/master/docs)
in the main repository and are published to the wiki from there when a stable
release is tagged, so they describe the latest release rather than unreleased work. For
documentation of changes that have not shipped yet, read `docs/` on `master`.

**Edit these pages via a pull request against `docs/`** — changes made directly
in the wiki are overwritten the next time it is published.

The pages originated in the
[planqi wiki](https://github.com/planqi/slashdiablo-maphack/wiki) and were
imported with their history. Pages covering features added after 1.9.9 are new.

## Installing

* [Installation](Installation.md) - what a release contains, where the files
  go, how to update and how to check which version is loaded

## BH Configuration

As of BH 1.9.9, there are two configuration files associated with BH. They are:

1. `BH.cfg`. This contains all of the advanced item display lines (`ItemDisplay`, `SkillList`, and `TabSkillList` lines). This file will be updated by the Slash Diablo Launcher.

2. `BH_settings.cfg`. This file contains all other settings. These settings can be overridden by the in-game menu. This file is up to the user to maintain, though they can start with a template.

Previous to 1.9.9, all configuration was in the `BH.cfg` file.

For examples of configs, see the User Configuration section below.

### Guides

Here are some guides to creating your own configuration files:
* [Advanced Item Display](Advanced-Item-Display.md)
* [Customize Monster Colors on Map](Monster-Colors.md)
* [Automap Info](Automap-Info.md) — the automap overlay, kill trackers, and the
  variables you can display
* [Run Tracker](Run-Tracker.md) — recording each run's statistics and drops to a
  file
* [Session Tracker](Session-Tracker.md) - time played, experience and deaths
  across a whole sitting on a character, and the files it keeps
* [Race Timer](Race-Timer.md) - runs timed against a route, with splits marked
  from what happens in the game
* [Codex](Codex.md) — the in-game reference window, its Runewords,
  Uniques, Sets, Recipes, Bases, Affixes, Monsters and Areas tabs and the chat commands
  that open them
* [Forge](Forge.md) - the window for choosing how monsters, chests, shrines and
  townsfolk look on the map, and for making item rules without editing a file
* [Chat Commands](Chat-Commands.md) - every command BH answers, and why
  the game's own list does not mention them

### Opening BH's windows

BH puts two buttons on the screen in a game, near the bottom left: `Tools` and
`Settings`.

* Ctrl-click `Settings` to open the settings.
* Ctrl-click `Tools` for a menu of the Codex, the Forge, the Race window and the
  Session window, and click the one you want. A tool's hotkey is shown beside it.
* Shift-drag either button to move it. The position is remembered in `UI.ini`.

The hotkey for the menu is on the Interface page of the settings, and each
window's is on the page of what the window is for. The Hotkeys page lists every
hotkey BH has, under the page each is set on, and any of them can be set there
too. A hotkey is the box at the right of a setting's row: click it and press a
key, or Escape to clear it. A box edged in amber is on a key another setting has
as well, and resting the mouse on it says which. Untick `Show Tools button` on
the Interface page to take the `Tools` button off the screen: the hotkeys still
open the menu and the tools.

### Reference tables

* [Classes](Classes.md)
* [Color Palette and Chat Colors](Color-Palette-and-Chat-Colors.md)
* [Gem Types](Gem-Types.md)
* [Item Link Format](Item-Link-Format.md) - how an item linked in chat is
  written, for tools that read or relay links
* [Monsters](Monsters.md)
* [Skills](Skills.md)
* [Skill Tabs](Skill-Tabs.md)
* [Stats](Stats.md)

### User Configurations
If you have done any customization of your BH.cfg file, feel free to add it here so that others can use your changes.

* M81's Custom Config: [ [Wiki](https://github.com/youbetterdont/bhconfig/wiki/User-Guide) | [BH.cfg](https://github.com/youbetterdont/bhconfig/releases/latest/download/BH.cfg) | [BH_settings.cfg](https://github.com/youbetterdont/bhconfig/releases/latest/download/BH_settings.cfg) ]
  - Defines a tier system that works well with the BH "Ping Level" feature
  - Defines all four filter levels (None, Minimal, Moderate, Aggressive)
  - Versions tracked with GitHub