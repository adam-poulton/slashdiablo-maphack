Installation
============

BH is a DLL that is injected into a running Diablo II. It is not an executable and there is nothing to run on its own.

Requirements:

* Diablo II: Lord of Destruction, patch 1.13c or 1.13d
* Windows
* A launcher or injector that loads `BH.dll` into the game.

## What is in the release archive

| File | Purpose |
| --- | --- |
| `BH.dll` | The maphack itself. This is the only file that has to be replaced when updating. |
| `BH_settings.cfg` | All settings other than item display. Yours to maintain; the in-game settings window writes back to it. |
| `BH.cfg` | Advanced item display rules (`ItemDisplay`, `SkillList`, `TabSkillList`). |
| `buffs.mpq` | Buff and debuff icons used by the screen info overlay. |
| `Installation.md` | This page. |

## First time Installation

1. Close Diablo II.
2. Unzip the archive into your Diablo II directory - the folder holding `Diablo II.exe` and `Game.exe`. All four files sit next to the executables, not in a subfolder.
3. Start the game through the Slash Diablo Launcher, or inject `BH.dll` into `Game.exe` with the injector you already use.

BH loads its configuration from the directory the DLL is in. If `BH_settings.cfg` is missing it falls back to `BH_Default.cfg`, and if that is missing too it starts with built-in defaults and says so in a message box.

## Updating an Installation

Replace `BH.dll` and keep the config files you already have. `BH.cfg` and `BH_settings.cfg` in the archive are starting points, so overwriting them discards any customisation you have made. `buffs.mpq` will almost never change, but replacing it alongside the DLL is harmless.

## Confirming which version is loaded

* Type `.version` in game.
* The version is drawn in the top right of the menus, and in the footer of the settings window (numpad 8 by default).

If nothing appears, the DLL was never injected. That is a launcher or injector problem rather than a BH one.

## Files BH creates

BH keeps the position, size and minimised state of its windows in `ui.ini`.

With the Account Manager enabled, saved accounts are stored in `BH_accounts.json`, with their passwords in plain text. Never hand this file to anyone.

What BH's other tools keep is in a `BH` folder beside `BH.dll`. Copy the folder to take it all to another machine, or one file of it to share that with someone:

| File | Holds |
| --- | --- |
| `forge-markers.json` | How the Forge marks monsters, chests and other things on the map |
| `forge-items.json` | The Forge's item rules |
| `race-routes.json` | The routes of the [race timer](https://github.com/adam-poulton/slashdiablo-maphack/wiki/Race-Timer) |
| `race-bests.json` | The best each route has been run |
| `sessions` | The sessions the [session tracker](https://github.com/adam-poulton/slashdiablo-maphack/wiki/Session-Tracker) has kept, a file to each |

With the run tracker enabled, each run's statistics and drops are written to your Diablo II `data` directory. See [Run Tracker](https://github.com/adam-poulton/slashdiablo-maphack/wiki/Run-Tracker).
