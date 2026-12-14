---
name: run-game
description: Run Diablo II with a BH build yourself, hidden and sandboxed, to check a change in game, see or measure how BH's windows and overlays are drawn, under D2GL with HD text as most players see it or under the game's own renderer, or reproduce something that only happens in a running game. Writes a report, with screenshots of what you ask to see. For putting a build in front of the user to test, use deploy-dev-bh instead.
---

# Run the game

`AgentHarness/bhctl.py` runs single player Diablo II in a sandbox on a hidden
desktop: nothing appears on the user's screen, and nothing reaches their installs,
saves or settings. The game runs the agent build of BH, which says what is on
screen, records everything BH draws, and photographs what D2GL presents. ADRs
0011 to 0015 are why it works this way; `AgentHarness/README.md` is the
reference for every command and the scenario format.

## Steps

1. **Check the machine** when a first command fails, or on a machine the
   harness has not run on: `python AgentHarness\bhctl.py doctor` lists what is
   missing and the command or variable that supplies it. The game install it
   copies from is `BHAGENT_GAME_SOURCE`, or else the one the registry names;
   never write a path into the harness.
2. **Build** the agent build, Release with the driver in it:
   `/t:BH /p:Configuration=Release /p:BHAgent=true`, giving `AgentRelease\BH.dll`.
   If `AgentHarness\bin\Release\AgentLaunch.exe` is missing, also `/t:AgentLaunch`.
   MSBuild is found with vswhere, as in the README.
3. **Write a scenario** for what the change should do: each claim a `check`, on
   `state` for what the game is doing, on `drawn` for what BH shows and where
   it stands against what is around it, and on `item` for what lies on the
   ground and the name the item filter gave it. Write it to outlast the next
   change to the window's layout, as the README's "Writing a scenario that
   lasts" says:
   - click a thing by what BH drew, `{"click": {"text": "+ Rule"}}` or
     `{"click": {"icon": "close", "row_of": {"text": "Quality"}}}`, never by a
     pixel read off a screenshot;
   - say where a thing is with relations to its label, heading or column
     (`below`, `row_of`, `same_left`, `set_in_from`, ...), not an `inside` box
     drawn around where it happens to be today;
   - keep what one step leaves for a later one with `"as"` and `{"ref": ...}`;
   - keep a pixel for what the canvas itself fixes (a HUD's place on screen, a
     spot to park the mouse) and an exact `rect` for when the pixels are the
     claim.
   A `drop` step lands an item the item capture recorded
   (`BHTests\fixtures\filter-cases.txt` has 1351). A change that needs a
   particular character plays a `character` save from `AgentHarness\fixtures\`;
   when none there fits, ask the user for one rather than making do. Add a
   `shot` of everything the user would want to look at: a check that holds takes
   no picture. Put the scenario in your scratchpad. `AgentHarness\scenarios\`
   is only for behaviour a player would lose without noticing and no unit test
   can reach (ADR 0021), never for how a window is laid out, worded or coloured.
   `forge-items.json` there is the worked example of a window driven this way,
   and `item-drops.json` of drops.
   When you do not yet know what to check, look first (below).
4. **Run it**: `python AgentHarness\bhctl.py scenario FILE.json`. It tears its
   run down whatever happens and prints where the report is. The game is drawn
   by D2GL with HD text, as most players see it. When the change is one a player
   would see, run it the other two ways as well before it is finished (below).
5. **Read the report**: `report.md`, then its screenshots with the Read tool:
   one for each `shot`, and a marked one for each check that failed. A failed
   check lists what BH drew instead, outlined in yellow, and what it measured
   against in cyan. An aimed action that found nothing, or more than one thing,
   stops the run and keeps that frame's draw log as `NN-aim.drawlog.json`. Fix the code or the scenario, rebuild, and
   run again until every check holds and the screenshots look right, which no
   check settles alone: alignment, clipping, overlap and colour are judged by eye.
6. **Show the user as you go**: while a feature is taking shape, send the
   `shot` pictures of each version worth a look with SendUserFile, so they can
   steer it early, not only once it is finished. Send the ones drawn by D2GL with
   HD text. Send one drawn another way only when it shows a difference the user
   should see, and say which it is.
7. **Run the kept scenarios** before a change to BH is finished:
   `python AgentHarness\bhctl.py scenario AgentHarness\scenarios`, under a
   minute for all of them. One that fails is a regression until shown otherwise.
8. **Report**: send `report.md` and the screenshots that show the result with
   SendUserFile. An in-game check the report settles is reported as checked by
   you, with its evidence and the renderer it ran under. Anything it cannot
   settle, such as timing, feel or a realm game, stays on the user's list as
   not yet checked.

## Which renderer

BH supports three ways of drawing the game. Design and judge a change by the
first, and check that it holds in the other two:

1. **D2GL with HD text**, the default, is what most players look at.
2. **D2GL with the game's own text**: `--d2gl "Feature.hd_text=false"`.
3. **GDI**, the game's own renderer: `--renderer gdi`. It is identical on every
   machine, so baselines are of it.

- A scenario runs all three ways unless it checks an exact `rect` of text: with
  HD text on, text is a pixel or two wider or narrower than without. Check such
  text by `text` and its relations, with a `tolerance` where an edge may move
  by a pixel.
- D2GL's other features, the HD cursor and the minimap among them, are off until
  the scenario turns them on: `"d2gl": {"Feature.hd_cursor": "true"}`.
- `"window": [1612, 840]` scales the game up as a player's window does. Without
  it the window is the in-game resolution and a screenshot's pixels are the
  game's.

## Looking first

To explore before writing checks, drive a run by hand:

```powershell
$id = python AgentHarness\bhctl.py create     # --setting "KEY=VALUE", --character FILE.d2s, --renderer gdi
python AgentHarness\bhctl.py launch $id       # returns at the main menu
python AgentHarness\bhctl.py enter $id        # into a game in Normal, or --difficulty
```

then loop on `state`, `drawlog --out FILE`, `shot FILE.png`, `input` and `drop`, keeping
the files in your scratchpad, and finish with `teardown $id`, every time,
including after a failure. `scenario --keep` leaves a scenario's run up for the
same, and prints its id as `run`.

Other agents' games are up at the same time, in the same folder. Use the id you
were given, never the newest folder in it. `runs` lists your worktree's runs and
the folder of each, for an id you have lost or a file the game wrote.

## What a run is like

- **Coordinates** are pixels of the canvas the game draws on: 800x600 in the
  menus, 1344x700 in a game. Clicks, crops, checks and a draw log's rectangles
  are all in them, under either renderer. A D2GL screenshot is the whole
  window, with the canvas scaled into it and centred, so measure positions from
  the draw log and not from such a picture.
- **The cursor** is drawn into every screenshot, and hovering shows tooltips.
  `move:` it somewhere empty first when the picture should show neither.
- **The keyboard** behaves as a real one: `text:` types into the game's boxes
  and BH's alike, and held keys (Alt for ground items, Shift and Ctrl for BH's
  shortcuts) are seen as held, but only within one `input` call or `do` step,
  which releases them at its end. A check that needs a key held says `hold`.
- **Settings** are BH's shipped defaults (`Packaging/BH_settings.cfg`, which
  also lists the hotkeys), the game's defaults and D2GL's with HD text on, not
  the user's, and the item filter is the shipped `Packaging/BH.cfg`.
- **BH's windows** start closed. Two bars are at the bottom left: ctrl+click
  `Settings` to open the settings, or `Tools` for a menu of the Codex, the Forge,
  Race and Session (`{"do": ["down:ctrl", {"click": {"text": "Tools"}}, "up:ctrl"]}`,
  then a plain click on the row). Numpad 8 also opens Settings, numpad 9 the
  Codex, and typing `.forge`, `.race` or `.session` in chat the others.
- **The world** is the Rogue Encampment, with nothing on the ground until a
  drop lands there. A dropped item exists only for the client: clicking it
  does nothing, and the filter's own rules decide whether it shows, by the
  character's level among other things.
- **Going elsewhere** is by the town's waypoint: `{"click": {"object": "Waypoint"}}`
  walks to it and opens it, as it does any object `state` lists, and the
  README gives where the game draws the menu's rows. Play `Daicos.d2s` to have
  every waypoint.
- **A flicker, a pause or a load** is what one screenshot misses: a screenshot
  waits for the game loop, which answers nothing while a game loads. A `record`
  step (or `bhctl record`) keeps every frame presented, under either renderer,
  and the report lays them out as spans of one picture each, with their times
  and a picture of each, which is how a frame of black or a picture held for
  half a second is measured.
- **What the draw log holds** is everything BH draws, and nothing the game or
  D2GL draws itself. A `frame` is the game's ornate border art, logged as the
  pixels it covers: one past each side of the box BH framed. An `icon` is a
  mark drawn in place of text (a close cross, a chevron, the resize grip) by its
  name, and a `window` is an open window by its title, over the whole of it.
- **Stopping a game** is `teardown`, or the end of a scenario. The user's own
  clients are `Game.exe` too, so a game is never ended by name. A run another
  worktree made is refused: leave it alone, and pass `--other-worktree` only when
  that run's own agent or the user has asked for it. A run also ends itself
  after an hour.
- **A command that stops at a dialog** prints the dialog's text and leaves the
  run up for `status` and `shot`; tear it down when done.
