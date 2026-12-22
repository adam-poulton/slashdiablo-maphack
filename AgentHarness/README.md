# Agent harness

Runs Diablo II for an agent, single player only, in a sandbox that cannot reach
the player's installs, saves, settings, realm accounts, screen, mouse or
keyboard. Why it is built this way is ADR 0011.

## What a machine needs

- Windows 10 1809 or later, Visual Studio with MSBuild, and Python 3.11 or
  later. The harness uses nothing outside Python's standard library.
- A Diablo II 1.13c install with the Slash Diablo mods (D2Template and
  SGD2FreeRes), to copy the game's files from. It is read and never written.
- D2GL in that install (`glide3x.dll` and `d2gl.mpq`), and a GPU. Without them
  every run needs `--renderer gdi`. A run draws with the D2GL installed there
  when it is created: `create` copies into the base whatever the install has
  changed since, and a report names the D2GL version its run drew with.

What differs from one machine to the next is read from the environment, and
nothing in the harness names a path of anyone's:

| Variable | Is | Default |
|---|---|---|
| `BHAGENT_GAME_SOURCE` | the install the base is copied from | the install the game's registry key names |
| `BHAGENT_ROOT` | where the base and the runs are kept | `~\.bhagent` |
| `BHAGENT_PLAYER_DIRS` | more folders for `snapshot` to watch, separated by `;` | none |

Set them where the shell that runs `bhctl` gets its environment: for an agent,
the `env` block of `.claude/settings.local.json`, which is not committed.

```powershell
python AgentHarness\bhctl.py doctor
```

says what the machine has of all this and what to do about what it lacks, and
exits 0 when a run can start.

## Building

```powershell
$msb = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -requires Microsoft.Component.MSBuild -find "MSBuild\**\Bin\MSBuild.exe" | Select-Object -First 1
& $msb /t:AgentLaunch /p:Configuration=Release /m BH.sln                    # -> AgentHarness\bin\Release
& $msb /t:BH /p:Configuration=Release /p:BHAgent=true /m BH.sln             # -> AgentRelease\BH.dll
```

A sandbox runs the agent build of BH, Release with the driver that answers
`state`, `wait`, `drawlog`, `drop`, `session`, `shot`, `record` and `leave` (ADR 0012). It builds
into folders of its own, so it and Release can both be built without either
rebuilding the other.

## Running

```powershell
python AgentHarness\bhctl.py base                  # once; create keeps it up to date after that
$id = python AgentHarness\bhctl.py create          # takes AgentRelease\BH.dll, or --bh <path>
python AgentHarness\bhctl.py launch $id            # hidden, returns at the main menu
python AgentHarness\bhctl.py enter $id             # a new Sorceress, into Normal
python AgentHarness\bhctl.py input $id key:numpad8 wait:0.5 text:Name
python AgentHarness\bhctl.py drop $id --capture BHTests\fixtures\filter-cases.txt --code rin --offset 3,2
python AgentHarness\bhctl.py session $id BHTests\fixtures\session-baal-runs.jsonl   # show a recorded session
python AgentHarness\bhctl.py wait $id main_menu    # until the game shows that screen
python AgentHarness\bhctl.py state $id             # the screen and its controls, or the character and the items around it
python AgentHarness\bhctl.py drawlog $id           # everything BH drew in one frame
python AgentHarness\bhctl.py shot $id out.png      # --crop X,Y,W,H for part of it
python AgentHarness\bhctl.py record $id out click:500,187 --seconds 3   # every frame presented meanwhile
python AgentHarness\bhctl.py leave $id             # save and exit the game
python AgentHarness\bhctl.py teardown $id          # always, when done
```

The runs of every worktree on the machine are side by side in one folder, and
other agents' games are usually among them. A run is known by the id `create`
printed, or that `scenario --keep` printed as `run`, and never by being the
newest folder. `runs` lists this worktree's, with each one's folder, for an id
that was lost or a file the game wrote; `runs --all` lists everyone's. A command
that changes a run (`launch`, `enter`, `drop`, `session`, `input`, `leave`,
`close`, `teardown`) refuses one another worktree made unless it is given
`--other-worktree`.

`create --setting "KEY=VALUE"`, repeatable, writes a line of `BH_settings.cfg`
in place of the shipped one. `input --help` and `drop --help` list what they
take. The `run-game` skill is the walkthrough for agents, from building to
reporting.

## Renderers

A run's game is drawn by one of two renderers, chosen when the sandbox is made:

| `create --renderer` | Draws | For |
|---|---|---|
| `d2gl`, the default | the game through D2GL with HD text on, as most Slash Diablo players see it (ADR 0015) | how BH looks and behaves, and every picture shown to someone |
| `gdi` | the game's own windowed renderer, the same on every machine | that BH is right without D2GL as well, and baselines |

BH supports both renderers, and D2GL with its HD text on or off. D2GL with HD
text comes first: it is what a change is designed and judged by, and the other
two are checked after it.

```powershell
$id = python AgentHarness\bhctl.py create                                   # D2GL with HD text
$id = python AgentHarness\bhctl.py create --d2gl "Feature.hd_text=false"    # D2GL with the game's own text
$id = python AgentHarness\bhctl.py create --renderer gdi                    # no D2GL
```

- `--window WIDTHxHEIGHT` is the window D2GL scales the game into, at least
  800x600. It defaults to the in-game resolution, 1344x700, where a pixel of a
  screenshot taken in a game is a pixel of the game.
- `--d2gl "SECTION.KEY=VALUE"`, repeatable, writes a setting of `d2gl.ini`.
  HD text is on unless a run sets `Feature.hd_text=false`. Everything else is
  D2GL's own default, not the player's: the HD cursor and the minimap are off
  until a run turns them on (`Feature.hd_cursor=true`, `Feature.mini_map=true`).
- What a sandbox needs of D2GL is not a run's to set: the window's place and
  style, the unlocked cursor, vertical sync and the frame rate cap.

Positions are the same under both. Everything `bhctl` takes or reports is in
pixels of the canvas, which is what the game draws on: 800x600 in the menus and
1344x700 in a game. Under GDI the window is the canvas. D2GL scales the canvas
to fit its window and centres it, and `bhctl` does the same arithmetic: a click
lands on the canvas pixel named, `shot --crop` cuts the canvas rectangle named,
and a check's outline is drawn where the screenshot shows the thing. A
screenshot itself is the whole window, so one of the menus has bars beside the
canvas, and one taken in a larger window is larger than the canvas.

With D2GL's HD text on, the game measures text in D2GL's fonts. Text BH draws
is then a pixel or two wider or narrower than under GDI, and the draw log says
so: check such text by `text` and where it stands against what is around it
(see "Finding what is drawn" below), and keep an exact `rect` for a scenario
that runs under one renderer.

## Recording what the screen showed

A screenshot is one frame, taken when the game loop gets to it, and the game
loop answers nothing while a game loads. A recording keeps every frame the
renderer presents, under either renderer, read on the thread that presents it
(D2GL's `SwapBuffers`, or the one `StretchBlt` a frame of the game's GDI
renderer), which goes on presenting while the game loop is busy. It is for what
one picture cannot show: a frame of black between two others, how long a
picture stayed up, how long the screen went without a new frame.

```powershell
python AgentHarness\bhctl.py record $id out click:500,187 --seconds 3
```

starts recording, sends the input, and stops 3 seconds after the input started.
`out\recording.json` lists every frame with the milliseconds the renderer
began presenting it at, how long reading it back held the renderer up (`read`),
its size, its mean colour, its share of black pixels and its mean difference
from the frame before (0 to 255 in each channel), and the mouse buttons and keys
the game was given, on the same clock. It cuts the frames into spans: a run of
frames each like the one before, so that a change of scene starts one and the
game's own animation, the weather and the cursor do not (a difference of 10 or
more), and a frame that turns black or stops being black starts one whatever
its difference. Each span says when it started and ended, how many
frames it has, the longest the screen went without a new frame while it was up,
its mean colour and whether it is black, and has a picture of its first and last
frame beside the file. A scenario's `record` step does the same, and lays the
spans out in the report as a table.

- Reading a frame back holds the renderer up, so a game presents a little less
  often while it is recorded, and a stretch of many frames, such as a loading
  screen, lasts longer. Each frame's `read` says by how much, and the report
  gives the total: take it off a time before comparing it with one from fewer
  frames.
- A frame is written by a thread of the driver's own. One presented while 32
  wait to be written is listed with `"dropped": true` and no pixels, so its
  time is kept and nothing is held up. A recording takes at most 2000 frames.

### Where the time went

A recording says how long the screen waited, not what the game was doing
meanwhile. `--samples` has the driver stop the game's threads about a thousand
times a second while it records and keep where each one was and the calls that
led there (`BH/Modules/AgentDriver/Sampler.h`), on the recording's clock:

```powershell
python AgentHarness\bhctl.py record $id out click:500,187 --seconds 3 --samples
python AgentHarness\samples.py out --from 199 --to 650 --tree
```

`samples.py` lists, for each thread and between two times of the recording, the
functions the time was spent in and under, and with `--tree` the calls as a
tree; `--focus TEXT` keeps only the samples with a function of that name in
them. A thread that was waiting is listed under what it waited in, which is how
a wait for a file read or for the renderer shows up.

- BH's functions are named from the PDB beside `AgentRelease\BH.dll`, so read
  the samples before building again. The game's are named by export, by
  `BH/D2Ptrs.h`, or as `Module+RVA`.
- The frame cap of a sandbox's D2GL (30 a second) is in every time taken there:
  a frame presented during a load waits for it. Compare builds under the same
  cap, and read a wait in the renderer as the cap's unless the samples show
  otherwise.
- The sampler stops threads, so a sampled stretch runs a little slower than an
  unsampled one. Take times from recordings without `--samples`.

## Characters and drops

A run plays a new level 1 Sorceress unless it is given a character:
`create --character FILE.d2s` plays a copy of that save, which `enter` picks
from the character list (`--difficulty nightmare` or `hell` for one that has
reached it). The file itself is never written. Characters worth playing again
are kept in `AgentHarness\fixtures\`:

| Save | Character |
|---|---|
| `Daicos.d2s` | level 99 Sorceress, Nightmare finished, so Hell is open |
| `Adam.d2s` | level 96 Necromancer, Hell finished |

`drop` lands an item next to the character as though the server had just sent
it: an item packet BH's item capture recorded ("Capture Item Drops: True"
writes `item-captures.txt` beside BH's configs), given a unit of its own and a
place `--offset` tiles away. It goes through BH's packet hook like any drop, so
it is named, coloured, noted and put on the map by the run's item filter, and
an item the filter hides never lands. `BHTests\fixtures\filter-cases.txt` holds
1351 recorded drops. The server knows nothing of a dropped item, so clicking
it does nothing.

`state` lists the items on the ground with the name the game shows for each,
which is the name the item filter gave it (ADR 0014). It lists the objects in
the rooms the game has loaded as `objects`, each by its row of objects.txt
(`txt`) and that row's `name`, which is `Waypoint` for every waypoint, with the
`canvas` point it stands on, off the canvas for one out of view. Two objects can
share an `id`: the `id` with the `txt` tells them apart. `canvas` beside the
character's `position` is where it stands, and `hovered` is the unit under the
mouse, which a click acts on, or null. `panels` names `waypoint` while the
waypoint's menu is open.

`session` puts a session log up in place of the session being played, for the
session HUD and window to show: a log as BH's session tracker writes them to
`BH\sessions`, such as `BHTests\fixtures\session-baal-runs.jsonl`, eight games
with a death and a level gained. A run only ever stands in the Rogue Encampment,
so this is how a session with a history is looked at. The log's clock stands at
its last event, so what is drawn does not change from one frame to the next,
and it stays up until a game is joined. A log that holds a timed run, such as
`BHTests\fixtures\session-race.jsonl`, goes up for the race HUD and window as
well.

## Scenarios

A scenario is a check of BH in a running game, written down so that it runs the
same way every time and reports what it found (ADR 0013):

```powershell
python AgentHarness\bhctl.py scenario AgentHarness\scenarios\smoke.json
python AgentHarness\bhctl.py scenario AgentHarness\scenarios\smoke.json --renderer gdi
python AgentHarness\bhctl.py scenario AgentHarness\scenarios    # all of them, three at a time
```

It creates and launches a run, goes through the steps, tears the run down, and
writes `report.md` and `report.json` to `AgentHarness\reports\<time>-<name>\`
(or `--out DIR`), with a screenshot for every `shot` step and every check that
does not hold. It exits 0 when every check holds, 1 when one does not, and 2
when the scenario could not finish. `--keep` leaves the run up afterwards and
prints its id. `--renderer` and `--d2gl "SECTION.KEY=VALUE"` draw the game that
way whatever the scenario says, which is how one scenario is run under GDI, or
with `Feature.hd_text=false`, as well. Given several files, or a folder, it runs
`--jobs` of them at a time (`-j`, default 3), each in a game of its own, and
exits with the worst result.

```json
{
  "title": "The settings hotkey opens BH's settings",
  "start": "game",
  "name": "Agent",
  "settings": {"Show Settings": "True, VK_F10"},
  "steps": [
    {"do": ["key:f10"]},
    {"check": "the window opens", "drawn": {"window": "Settings"}},
    {"do": [{"click": {"text": "Items"}}, "wait:0.5", "move:900,560"]},
    {"check": "a setting is named at the left of its row, its binding at the right",
     "drawn": {"text": "Not set", "row_of": {"text": "Hide gold when full"}, "right_of": {"text": "Hide gold when full"}}}
  ]
}
```

- `title` says what the scenario shows.
- `start` is `game` (the default) or `main_menu`.
- `character` is a character save to play, as `create --character` takes it,
  and `difficulty` the one to play it in (`normal`, the default, `nightmare` or
  `hell`). Without one the game is a new Sorceress named `name`, default
  `Agent`, in Normal.
- `settings` maps `BH_settings.cfg` keys to values, as `create --setting` does.
  A key the shipped file does not set is added, and the report notes it.
- `renderer` is `d2gl` (the default) or `gdi`. With `d2gl`, `window` is
  `[width, height]` and `d2gl` maps `d2gl.ini` settings to values, as
  `create --window` and `--d2gl` take them:
  `"d2gl": {"Feature.hd_cursor": "true"}`. Leave `renderer` and HD text out of a
  scenario that is not about them, so that it can be run every way.

Paths in a scenario are from the repository's root unless absolute.

Each step names one kind:

| Step | Does |
|---|---|
| `{"do": [ACTION, ...]}` | input, as `bhctl input` takes it, or aimed at what BH drew (below) |
| `{"wait": SCREEN or [SCREEN, ...], "timeout": 60}` | until the game shows one |
| `{"check": "what should be true", ...}` | a check, below |
| `{"drop": {"capture": FILE, "code": CODE, "nth": N}, "offset": [dx, dy]}` | a recorded item lands, as `bhctl drop` lands it; `"name"` picks by name, and `{"packet": HEX}` gives the packet itself |
| `{"session": FILE}` | a recorded session goes up, as `bhctl session` puts it |
| `{"shot": NAME, "crop": [x, y, w, h]}` | a screenshot for the report; `hold` and `during`, as a check takes them, picture it with keys held or mid-drag |
| `{"record": NAME, "seconds": 3, "during": [ACTION, ...]}` | every frame presented while the input is sent and until the seconds are up, at most 30, laid out in the report (see "Recording what the screen showed"); `hold` as a `shot` takes it |
| `{"drawlog": NAME}` | a draw log for the report |
| `{"leave": true}` | save and exit the game |
| `{"enter": true}` | back into a game, with the run's character |

A check holds when every part it has does, and is tried again until it does or
its `timeout` (default 5 seconds) runs out, so it needs no `wait:` before it.
The report says what it found, and pictures a check that does not hold. To see
something that does, take a `shot` of it.

- `"state": {PATH: VALUE, ...}`: each dotted path into `bhctl state`'s answer
  equals its value, as in `{"screen": "game", "game.panels": []}`. A list takes
  an index: `"size.0": 1344`.
- `"drawn": SELECTOR`: BH drew an item the selector picks out (see "Finding
  what is drawn"). With `"count": N` exactly N items match, and `"count": 0`
  means nothing like it was drawn. `"as": NAME` keeps the one item found, for a
  later step to measure against; such a check finds exactly one.
- `"item": {FIELD: VALUE, ...}`: an item on the ground has every field given:
  `code`, `name` (all of it as the game shows it, colour codes aside),
  `contains` (part of the name) and `id`. `count` works as for `drawn`, so
  `{"item": {"code": "aqv"}, "count": 0}` says the filter hid the arrows.
- `"baseline": NAME, "inside": [x, y, w, h]`: everything BH drew wholly within
  the rectangle is what it was when the baseline was recorded: the same text,
  boxes and lines, in the same places, colours and fonts. The baseline is
  `AgentHarness\baseline\<scenario>\NAME.json`, which is not committed, and
  `bhctl.py scenario FILE.json --rebaseline` records it in place of comparing,
  once two frames in a row are alike. A check has `drawn`, `item` or
  `baseline`, one of them. A baseline is of what the GDI renderer draws, so
  its scenario says `"renderer": "gdi"`.
- `"hold": [KEY, ...]` keeps keys held down while the check runs: `["alt"]`
  shows the items' names.
- `"during": [ACTION, ...]` sends input first, as a `do` does, and what it leaves
  held, the mouse button included, stays held while the check runs:
  `[{"press": SELECTOR}, {"move": SELECTOR}]` looks at something being dragged.
  It is let go of where the mouse is once the check is done.
- `"renderer": "gdi"` or `"d2gl"` is for what BH draws one way under one
  renderer and another way under the other, such as a see-through colour,
  which only D2GL draws as a blended line. A run drawn by the other renderer
  leaves the check out, and its report does not count it.

On the screenshot of a check that does not hold, what it matched is outlined in
magenta, and what it was measured against in cyan. A check that matched nothing
lists what read most like it, outlined in yellow: for a check with relations,
the items that have its own fields but stand wrong, and otherwise the right text
a pixel or a colour away. A baseline that does not hold outlines what is drawn now and was not in magenta, and where what is gone was
in yellow.

A baseline is what BH draws and not a picture of it, so the world behind a
window, the weather and the cursor cannot fail one, and a failure says which
text or box moved and from where. Keep the rectangle to a window whose contents
do not change by themselves: a clock in it would, and so would what BH draws on
the map under the window, which is somewhere else on every map: a scenario
with a baseline switches those off, with `"Session HUD": "False"`,
`"Show Automap On Join": "False, None"`, `"Display Level Names": "False, None"`
and `"Draw Destination": "False, None"` in its `settings`.

A baseline is for a change that is meant to leave what a window draws alone:
a refactor of how it is laid out or built. Write a scenario that opens the
window and checks a baseline of it, record it with `--rebaseline` on the code
as it was, make the change, and run the scenario again. No baseline is kept
in the repository and no scenario there checks one: a change that is meant to
alter how a window looks would only have to record it again.

### Finding what is drawn

The agent build logs everything BH draws in a frame, and a selector picks items
out of that log. Its fields say what the item is:

- `kind`: `text`, `box`, `frame`, `line`, `icon`, `image` or `window`.
- `text` (all of it, colour codes aside), `contains` (part of it), `font`,
  `color`, `alpha` (a line's, 255 for an opaque one) and `trans` (a box's mode
  as `D2GFX_DrawRectangle` takes it: 0, 1 and 2 a quarter, half and three
  quarters opaque, 5 the usual opaque one).
- `icon`: a mark BH draws in place of text, by its name: `close`, `filter`,
  `chevron-down`, `chevron-up`, `chevron-right`, `plus`, `minus`, `check`,
  `search`, `grip`, `handle`, `warning` or `lock`. Its rectangle is the square it was drawn in.
- `image`: an item's picture, by the name of its file, such as `invcap`. Its
  rectangle is what is shown of it.
- `window`: an open window, by its title. Its rectangle is the whole window,
  frame and all.
- `rect` (exactly `[x, y, w, h]`; a line's is the box around it) and `inside`
  (wholly within `[x, y, w, h]`), in canvas pixels.

Its relations say where the item is against others. Each takes a selector of
its own, and holds when at least one other item that selector picks stands
that way to the item. A list of selectors holds when each of them does, as in
`"column_of": [{"text": "Paths"}, {"text": "Not set"}]` for a band
across both; a key given twice in one object is refused, since JSON would keep
only the last.

| Relation | The item |
|---|---|
| `left_of`, `right_of` | ends before the other starts, or starts after it ends |
| `above`, `below` | likewise, up and down |
| `row_of`, `column_of` | shares a row of pixels with it, or a column |
| `within` | is wholly inside it |
| `same_left`, `same_right`, `same_top`, `same_bottom` | has that edge where the other has it |
| `set_in_from` | starts further right than it, as a row set in under a heading does |
| `same_text` | is text that reads as the other does |

`"tolerance": N` beside the relations lets each of them be N pixels out: edges N
apart are the same, and things that overlap by N are still beside each other.
`{"ref": NAME}` is the item an earlier check kept `"as"` NAME, as it was drawn
then, and stands only where a relation takes a selector.

```json
{"check": "the second field of every such row starts in the one column",
 "drawn": {"text": "Tracker", "row_of": {"text": "Sound"}, "same_left": {"text": "Announced"}}}
```

An action in a `do` can be aimed at what BH drew rather than at a pixel:
`{"click": SELECTOR}`, and likewise `rclick`, `move`, `press` and `release`,
or `{"drag": SELECTOR, "by": [dx, dy]}` and `{"wheel": SELECTOR, "notches": N}`
(up for more than 0). When the step comes to it, the action
waits (`"timeout"`, default 5 seconds) for exactly one item the selector picks,
and lands in the middle of it. Finding none, or more than one, ends the run, and
the frame's draw log is kept beside the report as `NN-aim.drawlog.json`. The
report says what each action found and where it went.

```json
{"do": [{"click": {"icon": "chevron-down", "row_of": {"text": "Icon"}}}, "wait:0.6",
        {"click": {"text": "Diamond"}}, "wait:0.6", "move:900,620"]}
```

A `click`, `rclick` or `move` can be aimed at an object in the world instead,
by its name as `state` lists it: `{"click": {"object": "Waypoint"}}`. When the
step comes to it, the action takes the nearest such object, walks toward it a
click at a time until it is within 200 pixels of the character (the game walks
only a little way toward a unit clicked from farther off), turning aside from a
spot a unit or a wall would stop it at, then moves the mouse about where the
object stands until `hovered` says the game has it under the mouse, and acts
there. Its `timeout` is 30 seconds by default; running out ends the run and
keeps the state it last read as `NN-aim.state.json`.

```json
{"do": [{"click": {"object": "Waypoint"}}]},
{"check": "the waypoint opens", "state": {"game.panels": ["waypoint"]}, "timeout": 10}
```

The game draws the waypoint's menu itself, so a destination is a pixel the
canvas fixes. In a 1344x700 game the act tabs are along y 126, at x 388, 450,
512, 575 and 637 for acts I to V, and the first row's name is at 500,187, each
row after it 35 pixels lower: `"click:500,222"` takes the second waypoint of the
act shown. A new character has only the Rogue Encampment's; `Daicos.d2s` has
them all.

### Writing a scenario that lasts

A window's layout changes from one week to the next, and a scenario that names
its pixels has to be written again each time. Name what the scenario is about
instead, and leave the pixels to the window:

- Click a thing by its text or its icon, and narrow it with a relation when the
  same text is drawn twice: `{"icon": "close", "row_of": {"text": "Quality"}}`.
  A coordinate is for a place, not a thing: the mouse moved off the window, a
  click on empty ground.
- Say where a thing is against what it belongs with: its label, its heading,
  the other fields in its column. "Under its label" is `below` and `same_left`
  of the label; a list's rows are `left_of` the editor beside it.
- Keep what one step leaves for another with `"as"`, and check against it with
  `same_text` or a relation to the `ref`, rather than writing down what the
  earlier step happened to leave.
- Keep `inside` for a place the canvas fixes and not a layout, such as a HUD at
  the top of the screen, and `rect` for when the pixels are the claim, in a
  scenario that runs under one renderer.
- Give a `"count": 0` check fields only. A relation whose other item is gone
  holds for nothing, so the check would hold whether or not the thing it is
  about is drawn.
- A crop is evidence for whoever reads the report, never a claim, so a fixed
  one is fine.

`AgentHarness\scenarios\` holds what a player would lose without noticing and
only a running game can show (ADR 0021):

| Scenario | Shows |
|---|---|
| `smoke.json` | BH loads, opens each window, and is there again in the next game |
| `item-drops.json`, `item-drops-high-level.json` | the item filter names and hides recorded drops, for a new character and for Daicos in Hell |
| `forge-items.json` | a rule made in the Forge names the item it matches as it drops, in the next game too |
| `session.json` | the session HUD moves only when asked, and keeps out of the game's way |
| `race-games.json` | a run carries on into the next game and is finished there |

A scenario written to check a change stays in a scratch folder. How a window is
laid out, worded or coloured is not for a scenario here: it changes on purpose,
and what it is made from is tested in `BHTests`.

## Tests

The harness's logic that needs no game is tested with
`python -m unittest discover -s AgentHarness`.

`snapshot` and `compare` record the player's registry keys and game folders, to
show a run changed none of them.

## Rules

- A run is torn down when its work is done, by the worktree that made it. The
  launcher ends its game after an hour regardless. `sweep` removes this
  worktree's runs whose game has ended, and any other sandbox without a running
  game that nothing has written to for an hour.
- The harness reads the game source to build the base and never writes to any
  install. It never connects to a realm and holds no credentials.
- Only `bhctl` and `AgentLaunch` stop a game. Never kill a `Game.exe` by name:
  the player's own clients are `Game.exe` too.
- A screenshot of a run D2GL draws comes from the driver, never from the
  window: read from outside, such a window gives back the player's own screen.
