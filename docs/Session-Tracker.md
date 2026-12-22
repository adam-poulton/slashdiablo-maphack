The session tracker keeps track of a sitting on a character: how long you have
played, how many games, how much experience you have gained and how fast it is
coming, where you spent the time, and how often you died. It shows it in a
small HUD over the game and in a window of its own.

It is on by default, and it runs beside the [run tracker](Run-Tracker.md)
without changing it: the run tracker's variables, its settings and its CSV file
are exactly as they were. Timing a run against a route, with splits, is the
[race timer](Race-Timer.md)'s, which is a tool of its own.

## What a session is

A session belongs to one character in one game client. It starts the first time
you join a game on that character and carries on from game to game. Joining a
game on another character starts that character's own session, and coming back
picks the first one up where it left off.

Two clocks run through a session:

* **Session time** is the time since the session started, including the time
  you spend in the lobby between games.
* **Play time** is the time spent inside games only.

Rates are worked out over play time, so waiting for the next game does not drag
your experience per second down.

## The HUD

The HUD shows the session over the game, at the top of the screen until you
move it. It has three views, which show these until you
[choose others](#choosing-what-the-hud-shows):

* **Line** - one line: session time, the game's number and how long it has run,
  and experience per second over the session.
* **Compact** - two figures to a row, with short names: session time and time
  played, the game's number and time, and the session's rate beside the rate over
  the last minute.
* **Full** - one figure to a row, with its name in full: session time, the game's
  number and time, experience per second over the session and the game, the level
  and how long the rest of it takes, kills and kills/m, champion and
  unique kills, deaths, and the last drop.

The HUD takes no clicks. Clicking, dragging or scrolling on it does what it
would have done had the HUD not been there, so it cannot be moved or changed by
accident in a fight. To change it you ask:

* `.hud line`, `.hud compact` or `.hud full` picks a view, as do the `HUD layout`
  setting and the `Next HUD layout` hotkey.
* `.hud move`, the `Move HUD` hotkey or the `Move HUD` button on the
  `HUD` tab of the session window lets you place it. The HUD is outlined: drag it anywhere, turn the
  mouse wheel over it to step through its views, and press Escape when done. The
  session window gets out of the way meanwhile and comes back after.

The HUD remembers the corner or edge it is nearest to, so one placed at the
bottom right stays at the bottom right in another view or at another
resolution. It is not drawn while one of the game's own panels (inventory,
character, stash and so on) covers its half of the screen.

### Choosing what the HUD shows

The `HUD` tab of the session window sets what each view shows and how the HUD is
drawn. Pick a view at the top: the HUD goes to that view, and both the HUD and
the preview at the bottom of the tab change as you work.

* `Shown` is what the view has, in order, and `Available` the rest, under headings
  that a click folds and unfolds. The search box narrows `Available`.
* Hold a figure and drag it to put it elsewhere in `Shown`, to add it from
  `Available`, or to take it off by letting go of it over `Available`. Escape
  puts it back.
* Or click a figure, then the mark at the end of its row: the cross takes it off
  and the plus adds it at the end. `Ctrl` with the up and down arrows moves the
  one picked in `Shown`. A view always keeps at least one figure.

| Figure | In the config | What it is |
| --- | --- | --- |
| **This session** | | |
| Session time | `session` | Time since the session started, lobby included |
| Time played | `played` | Time spent in games |
| Average game time | `avggame` | How long your finished games took |
| Games/h | `gameshour` | Finished games per hour, lobby included |
| Deaths | `deaths` | Times you died this session |
| Drops | `drops` | Items your filter pinged |
| Last drop | `lastdrop` | The last item your filter pinged |
| **This game** | | |
| Game number | `game` | How many games you have joined |
| Game time | `gametime` | How long this game has run |
| Game name | `gamename` | What this game is called |
| Players | `players` | Players in this game |
| Area | `area` | The area you are in |
| Area level | `arealevel` | The level of the area's monsters |
| **Experience** | | |
| Session XP rate | `xp` | Experience per second over the time played |
| Recent XP rate | `recentxp` | Experience per second over the last minute |
| Game XP rate | `gamexp` | Experience per second in this game |
| XP gained | `gained` | Experience this session, less what deaths took |
| Game XP gained | `gamegained` | Experience this game, less what deaths took |
| Level progress | `progress` | How far through the level you are |
| Time to level | `tolevel` | Time played to the next level, at the session's rate |
| Games to level | `gamestolevel` | Games to the next level, at your average game |
| Levels gained | `levels` | Levels gained this session |
| **Kills this session** | | |
| Kills | `kills` | Monsters of every kind that died in view |
| Kills/m | `killsmin` | Per minute over the time played |
| Kills/s | `killssec` | Per second over the time played |
| Champion kills | `champions` | Champions that died in view |
| Champions/m | `championsmin` | Per minute over the time played |
| Champions/s | `championssec` | Per second over the time played |
| Unique kills | `uniques` | Uniques, super uniques and act bosses that died in view |
| Uniques/m | `uniquesmin` | Per minute over the time played |
| Uniques/s | `uniquessec` | Per second over the time played |
| **Kills this game** | | |
| Game kills | `gamekills` | Monsters of every kind that died in view |
| Game kills/m | `gamekillsmin` | Per minute over this game |
| Game kills/s | `gamekillssec` | Per second over this game |
| Game champion kills | `gamechampions` | Champions that died in view |
| Game champions/m | `gamechampionsmin` | Per minute over this game |
| Game champions/s | `gamechampionssec` | Per second over this game |
| Game unique kills | `gameuniques` | Uniques, super uniques and act bosses that died in view |
| Game uniques/m | `gameuniquesmin` | Per minute over this game |
| Game uniques/s | `gameuniquessec` | Per second over this game |
| **Last game** | | |
| Last game time | `lasttime` | How long the game before this one took |
| Last game XP gained | `lastgained` | Experience in it, less what deaths took |
| Last game XP rate | `lastxp` | Experience per second in it |
| Last game kills | `lastkills` | Monsters of every kind that died in view |
| Last game champion kills | `lastchampions` | Champions that died in view |
| Last game unique kills | `lastuniques` | Uniques, super uniques and act bosses that died in view |
| **Clock and connection** | | |
| Time of day | `clock` | The time on your computer's clock |
| Ping | `ping` | Milliseconds to the game server and back |

Every kind of monster counts towards `Kills`, champions and uniques among them.
The rates under `Kills this session` are over the time played, and those under
`Kills this game` over the game you are in. A figure there is nothing to say of
yet, such as the last game's in the first game, is a dash, and the last drop is
left out until there has been one.

## The session window

`Session` in the menu of the `Tools` button, `.session`, or the `Session window`
hotkey, opens the window on its `Sessions` tab. The sessions are listed on the
left, the one you are playing first, and the one picked is shown on the right:
whose it is, when it began, and four tabs.

* **Overview** - session time and time played, games, deaths, kills and drops;
  experience gained, lost to deaths and per second, over the time played, with
  lobby time counted, and over the last minute and five; levels gained and how
  long the next level is at this rate; and the game you are in.
* **Games** - every game of the session under the kind of run it was, with its
  length, experience, experience per second and level. A run is named for its
  games without the number they end in, so `baal-12` and `baal-13` are both
  `baal`, and a run with two finished games or more opens with what they
  average.
* **Kills** - the areas you fought in, with what died there, how long you
  spent and the experience earned; the kinds of monster killed; and every
  unique monster, super unique and act boss, with when it died and where.
* **Drops** - every drop the item filter pinged: when, the item in the colour
  it was announced in, where it fell, which game, and its ping tier.

The search box at the top filters the tab you are on, by any text on the row: a
game's name, an area, a monster, an item.

The `New session` button, `.session new` and the `Start new session` hotkey each end
the session and start another from the game you are in. The button asks first.

### Past sessions

Under `Past sessions` is every session there is a file of, newest first, with
when it began and the character. They are the sessions of every character and
every game client of this install.

Click one, or walk to it with the arrow keys, to show it on the right, on the
tab you were on. The box over the list narrows it to the sessions whose
character or date has the text typed, such as `sorc` or `27 Nov`, and a click on
the heading folds them away. Click `This session`, or close the window, to go
back to the one you are playing. The HUD and the automap variables stay on the
session you are playing throughout.

`Past sessions`, under the list, is how many are kept: the latest 25, 50, 100, 200,
500 or 1,000, `Unlimited`, or `None` to save no more of them. Once there are that many, the oldest is deleted as a
new one is started. Under it is how many are saved, the one you are playing among
them. Picking fewer than there are deletes nothing there and then: the line says
how many the next session deletes, and until it starts you can pick more again.

A session is listed once it has been written to its file. The first time
the window is opened on a folder of many sessions it reads them a few at a time,
and the footer says how many are still to come.

### What counts as a kill

A monster counts when BH saw it alive and then saw it dead. The game only tells
your client about monsters near you, and never says who landed the blow, so
these are monsters that died in view: yours and your party's alike, and not the
ones that died across the map. Experience is the exact measure of what you
earned.

Townspeople, mercenaries, summons, walls, doors and bone prisons are left out,
by what the game's own monster table says of them, and so are the tentacles and
the clone Baal throws up during his fight.

### What counts as a drop

An item on the ground that your item filter pings: shown on the map, at or
under your `Ping tiers <=` setting. An item is one drop however often it is
pinged. As with the run tracker, items in a town are left out, and so is
anything a rule marks `%NOTRACK%`. The run tracker's own
`Run Details Ping Level` has no say here, nor this in that.

## Automap variables

The session's figures are also [automap variables](Automap-Info.md), so they
can go on the automap and in run tracker columns like any other:

```
AutomapInfo[18]:        Session: %SESSIONTIME% (%SESSIONPLAYTIME% played)
AutomapInfo[19]:        XP: %SESSIONXPPERSEC% (now %RECENTXPPERSEC%)
```

| Variable | Meaning |
| --- | --- |
| `%SESSIONTIME%` | Time since the session started |
| `%SESSIONPLAYTIME%` | Time spent in games this session |
| `%SESSIONXPGAINED%` | Experience gained this session, less any lost to deaths |
| `%SESSIONXPPERSEC%` | Experience per second over the session's play time |
| `%SESSIONXPPERSECLONG%` | Same, at full precision |
| `%RECENTXPPERSEC%` | Experience per second over the last minute of play |
| `%SESSIONLEVELS%` | Levels gained this session |
| `%SESSIONDEATHS%` | Deaths this session |
| `%SESSIONKILLS%` | Monsters that died in view this session |
| `%SESSIONDROPS%` | Drops the item filter pinged this session |

## Settings

On the Session page of the settings window:

```
Session Tracker: True
Session History Kept: 200
Session HUD: True
Session HUD View: 0
Session HUD Text Size: Small
Session HUD Name Color: Gray
Session HUD Figure Color: White
Session HUD Background Opacity: 50
Session HUD Background Color: 0x00
Session HUD Border Color: 0xC6
```

* **Session tracker** - turns the tracker on. With it off nothing is tracked,
  the HUD is not drawn and the variables above are empty.
* **Past sessions to keep** - each session is written to a file of its own, which
  is what the session window lists as a past session, and this is how many of those
  files are kept: `Latest 25`, `50`, `100`, `200`, `500` or `1,000`, or `Unlimited`,
  which is `0` in the config. Past that the oldest are deleted, when BH loads and
  whenever a new one is started. `None`, which is `-1` in the config, writes no more
  and deletes nothing. It is under the list in the session window too.
* **Session HUD** - shows the HUD.
* **HUD layout** - `Line` (0), `Compact` (1) or `Full` (2).
* **Appearance** - the row the next six are under, which shows the HUD's text
  and panel as they will be drawn and follows each change. Click it, or press
  Enter or the right arrow on it, to open them under it. They start put away
  whenever the settings window opens, and a search finds them all the same.
* **Text size** - `Small`, `Medium` or `Large`. The space around the text grows
  with it.
* **Label color** and **Number color** - the colors of what names a figure and of
  the figure: `White`, `Red`, `Green`, `Blue`, `Gold`, `Gray`, `Black`, `Tan`,
  `Orange`, `Yellow`, `Dark green` or `Purple`.
* **Background opacity** - how solid the panel behind the text and its border
  are: 0, 25, 50, 75 or 100 percent, where 0 is no panel at all.
* **Background color** and **Border color** - the colors of the panel and of the
  line round it, as numbers in the game's palette. Click one in the settings
  window to pick it from all of them.

The last six are on the `HUD` tab of the session window too, which `Open
Session` beside `HUD stats` opens. What each view shows is set only there, and kept as the names in the table above, in order:

```
Session HUD Line Figures: session, game, gametime, xp
Session HUD Compact Figures: session, played, game, gametime, xp, recentxp
Session HUD Full Figures: session, game, gametime, xp, gamexp, progress, tolevel, kills, killsmin, champions, uniques, deaths, lastdrop
```

And the hotkeys, under `Keys` on the same page, none of them bound until you
bind them:

```
Show Session: True, None
Session HUD Cycle View: None
Session HUD Position: None
Session New: None
```

Where the HUD was placed is kept in `UI.ini`, with the windows' positions.

## Session files

With history kept, each session is written to the `BH\sessions` folder beside
`BH_settings.cfg`, in a file named for when it started, the character and the
client that wrote it:

```
BH/sessions/20261127-224014-Sorc_One-21672.jsonl
```

The file is a log: one line of JSON for each thing that happened, added as it
happens, so a session is on disk even if the game crashes. `t` is milliseconds
since the session started and `e` is the kind of event.

```
{"t":0,"e":"session","v":1,"start":1795779614,"account":"...","realm":"...","char":"Sorc_One","class":1,"hardcore":false,"expansion":true,"bh":"1.10.1"}
{"t":0,"e":"join","game":"baal-12","diff":2,"level":87,"exp":2097310703}
{"t":0,"e":"area","area":109,"town":true,"name":"Harrogath"}
{"t":0,"e":"players","count":8}
{"t":41000,"e":"area","area":131,"town":false,"name":"Throne of Destruction"}
{"t":64000,"e":"exp","exp":2097999999}
{"t":64000,"e":"kills","area":131,"class":571,"name":"Minion of Destruction","tier":"normal","n":4}
{"t":64100,"e":"level","level":88}
{"t":66000,"e":"notable","area":131,"class":571,"name":"Lister the Tormentor","kind":"Minion of Destruction","tier":"superunique","su":65}
{"t":67000,"e":"drop","id":77,"name":"Ist Rune","code":"r24","quality":2,"color":8,"ping":1,"area":131,"areaName":"Throne of Destruction"}
{"t":70000,"e":"death"}
{"t":91000,"e":"leave"}
```

| Event | Says |
| --- | --- |
| `session` | Who the session belongs to and when it started (`start`, seconds since 1970) |
| `join` | A game was joined: its name, difficulty (0 Normal, 1 Nightmare, 2 Hell), and the level and experience you came in with |
| `leave` | The game was left |
| `area` | You entered an area (its number in `Levels.txt`), its name, and whether it is a town |
| `players` | The number of players in the game changed |
| `exp` | Your experience total changed. Written at most once a second while it is moving |
| `level` | You reached a level |
| `death` | You died |
| `kills` | `n` monsters of one kind (`class`, their row in `MonStats.txt`) and one `tier` (`normal`, `minion` or `champion`) died in view in an area. Written at most once a second |
| `notable` | One unique monster died in view: its own `name`, the `kind` of monster it is, its `tier` (`unique`, `superunique` or `boss`), and for a super unique its row in `SuperUniques.txt` as `su` |
| `quest` | A quest's state changed: its place in the game's quest state, and the sixteen `bits` the game keeps for it |
| `drop` | The item filter pinged an item: its unit `id`, name, item `code`, `quality`, the text `color` it was announced in, the `ping` tier of the rule, and where it fell |

A tool reading these files should skip any line or kind of event it does not
know, as later versions will add more.

`index.json` in the same folder is what the past sessions are listed from: a summary
of each file, worked out by reading it once. It holds nothing the files do not,
and BH writes it again from them if it is deleted.

## Related

* [Race Timer](Race-Timer.md) - runs timed against a route, with splits
* [Automap Info](Automap-Info.md) - every variable that can be shown
* [Run Tracker](Run-Tracker.md) - one CSV row per game
* [Chat Commands](Chat-Commands.md) - `.session` and `.hud` among the rest
