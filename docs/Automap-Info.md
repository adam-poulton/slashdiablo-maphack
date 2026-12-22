The automap overlay shows a configurable block of text in the corner of the
automap. Each line is one `AutomapInfo` entry in `BH_settings.cfg`, numbered
from 0:

```
AutomapInfo[0]:         Game: %GAMENAME%
AutomapInfo[1]:         Password: %GAMEPASS%
AutomapInfo[2]:         Area lvl: %AREALEVEL%
```

The numbers must be sequential with no gaps. If you comment a line out,
renumber the ones below it, or the remaining lines will not all display.

Any text you write is shown as-is; `%VARIABLE%` placeholders are substituted
each frame.

## Text size, color and background

Under `Automap text` on the Automap page of the settings window:

```
Automap Info Customize: False
Automap Info Text Size: Medium
Automap Info Text Color: Gold
Automap Info Background Opacity: 0
Automap Info Background Color: 0x00
Automap Info Border Color: 0xC6
Automap Info Minimap Font: True
```

* **The tick box on the `Automap text` heading** (`Automap Info Customize` in the
  file) - whether the settings below are used. Off, as it is to start with, the lines are plain gold text, as they were in BH 1.10.1 and before,
  and D2GL's minimap draws them in its own font, size and place, the first of them
  beside its clock.
* **Appearance** - the row the next five are under, which shows the text and its
  panel as they will be drawn and follows each change. Click it, or press Enter
  or the right arrow on it, to open them under it. They start put away whenever
  the settings window opens, and a search finds them all the same.
* **Text size** - `Small`, `Medium` or `Large`. The lines are spaced to suit.
* **Text color** - `White`, `Red`, `Green`, `Blue`, `Gold`, `Gray`, `Black`,
  `Tan`, `Orange`, `Yellow`, `Dark green`, `Purple` or `Rainbow`. `Rainbow` runs red,
  orange, yellow, green, blue and purple along each line, always moving.
* **Background opacity** - how solid the panel behind the lines and its border
  are: 0, 25, 50, 75 or 100 percent, where 0 is no panel at all.
* **Background color** and **Border color** - the colors of the panel and of the
  line round it, as numbers in the game's palette. Click one in the settings
  window to pick it from all of them.
* **Match the D2GL minimap font** - with D2GL's minimap and HD text on, the lines are in the
  small capitals of the minimap's clock. Off, they are in the game's own font, as
  they always are without the minimap or HD text.

With D2GL's minimap and HD text on, the lines are shown while the automap is closed
too. Customized, they are under the minimap, or over it with D2GL's `Text over map`.

The text color is what a line is drawn in until it says otherwise. The game's own
color codes work in a line and win over it, as in
`AutomapInfo[0]: ÿc5Area lvl: ÿc0%AREALEVEL%`, in a config file saved as ANSI
rather than UTF-8. The item filter's color names, such as `%WHITE%`, do not work
here.

## Kill tracking (as of BH 1.9.10)

BH counts monsters that die near you and reports both raw counts and rates.
Kills are split three ways: **total**, **champion** packs, and **unique**
monsters (super uniques and bosses). A monster counted as a champion is not
also counted as a unique.

| Variable | Meaning |
| --- | --- |
| `%TOTALKILLED%` | Monsters killed this game |
| `%UNIQUEKILLED%` | Unique monsters killed this game |
| `%CHAMPKILLED%` | Champions killed this game |
| `%TOTALKILLSPERMIN%` | Total kills per minute this game |
| `%UNIQUEKILLSPERMIN%` | Unique kills per minute this game |
| `%CHAMPKILLSPERMIN%` | Champion kills per minute this game |
| `%TOTALKILLSPERSEC%` | Total kills per second this game |
| `%UNIQUEKILLSPERSEC%` | Unique kills per second this game |
| `%CHAMPKILLSPERSEC%` | Champion kills per second this game |

Each of these has a previous-game counterpart, so you can keep the last run's
numbers on screen while the current one is still in progress. The naming is not
consistent between the two groups: the raw counts use an underscore and the
rates do not.

| Variable | Meaning |
| --- | --- |
| `%LAST_TOTALKILLED%` | Monsters killed last game |
| `%LAST_UNIQUEKILLED%` | Unique monsters killed last game |
| `%LAST_CHAMPKILLED%` | Champions killed last game |
| `%LASTTOTALKILLSPERMIN%` | Total kills per minute last game |
| `%LASTUNIQUEKILLSPERMIN%` | Unique kills per minute last game |
| `%LASTCHAMPKILLSPERMIN%` | Champion kills per minute last game |
| `%LASTTOTALKILLSPERSEC%` | Total kills per second last game |
| `%LASTUNIQUEKILLSPERSEC%` | Unique kills per second last game |
| `%LASTCHAMPKILLSPERSEC%` | Champion kills per second last game |

A typical setup showing this game's kills with last game's for comparison:

```
AutomapInfo[10]:        Last (U/C/T): %LAST_UNIQUEKILLED% / %LAST_CHAMPKILLED% / %LAST_TOTALKILLED%
AutomapInfo[11]:        Kills (U/C/T): %UNIQUEKILLED% / %CHAMPKILLED% / %TOTALKILLED%
AutomapInfo[12]:        Kills/m (U/C/T): %UNIQUEKILLSPERMIN% / %CHAMPKILLSPERMIN% / %TOTALKILLSPERMIN%
```

### What gets counted

A monster is counted when BH has seen it alive and then sees it dead, within the
rooms loaded around you in the current act. Monsters that die far away, or that
were already dead before you arrived, are not counted. This means the numbers
track what you personally cleared rather than everything that died in the game.

A list of non-monster units — traps, summons, and similar things that would
otherwise inflate the count — is excluded. Rates are computed against elapsed
game time, so they start noisy and settle as a run goes on.

## Experience and pacing

| Variable | Meaning |
| --- | --- |
| `%CHARXP%` / `%CHARXPPERCENT%` | Experience, and percent through the level, **as of joining the game** |
| `%CHARLEVEL%` / `%CHARLEVELPERCENT%` | Character level and percent through it, as of joining the game |
| `%CURRENTCHARXP%` / `%CURRENTCHARXPPERCENT%` | Experience and percent through the level, right now |
| `%CURRENTCHARLEVEL%` / `%CURRENTCHARLEVELPERCENT%` | Character level and percent through it, right now |
| `%LASTXPGAINED%` | Raw experience gained last game |
| `%LASTXPPERCENTGAINED%` | Percent of a level gained last game |
| `%LASTXPPERSEC%` | Percent per second last game |
| `%LASTXPPERSECLONG%` | Same, at full precision |
| `%GAMESTOLVL%` | Estimated games remaining to level, based on the last game |
| `%TIMETOLVL%` | Estimated time remaining to level |
| `%LASTGAMETIME%` | Length of the last game, formatted |
| `%LASTGAMETIMESEC%` | Length of the last game in seconds |

`%GAMESTOLVL%` and `%TIMETOLVL%` extrapolate from your most recent run, so they
swing widely after an unusually fast or slow game, and they reset when you
switch characters.

## Game and session

| Variable | Meaning |
| --- | --- |
| `%GAMENAME%` / `%GAMEPASS%` / `%GAMEDESC%` | Current game name, password, description |
| `%RUNNAME%` | Game name with any trailing digits stripped, so `baal12` and `baal13` share the run name `baal` |
| `%GAMEDIFF%` | Current difficulty |
| `%GAMEIP%` | Game server IP |
| `%PING%` | Current ping |
| `%GAMETIME%` | Elapsed time in the current game |
| `%REALTIME%` | Wall clock time |
| `%JOINDATE%` / `%JOINTIME%` | When you joined the current game |
| `%SESSIONGAMECOUNT%` | Games played this session |
| `%AVGPLAYERCOUNT%` | Most frequently observed player count for the current game |
| `%AREALEVEL%` | Monster level of the area you are in |
| `%LEVEL%` | Name of the area you are in |
| `%CHARNAME%` / `%ACCOUNTNAME%` | Character and account name |
| `%DROPS%` | Items tracked as dropped this run |

`%AREALEVEL%` accounts for whether the character is classic or expansion, so it
reports the value that actually applies to your monsters.

## Session tracker

The [session tracker](Session-Tracker.md) follows a whole sitting on a
character rather than one game. Its rates are over the time spent in games, so
time in the lobby does not lower them.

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

## Race timer

The [race timer](Race-Timer.md) times a run against a route. Both are empty
while no run is being timed.

| Variable | Meaning |
| --- | --- |
| `%RUNTIME%` | The clock of the run being timed |
| `%RUNSPLIT%` | The split the run is on |

## Overlay position

The overlay is drawn relative to the automap, using centering constants that
assume vanilla resolutions. On other resolutions it can sit noticeably off. Two
settings shift the native terrain and the BH icons together to correct this:

```
Automap Offset X: -36
Automap Offset Y: -4
```

Both default to `0`, and this only applies to 1.13c. The values above were found
to work for HD3 at 1344x700; other setups need their own numbers, found by
trial and error.

## Related

* [Run Tracker](Run-Tracker.md) — writing these same statistics to a file
* [Session Tracker](Session-Tracker.md) - what a session is, and the files it keeps
* [Race Timer](Race-Timer.md) - runs timed against a route, with splits
* [Advanced Item Display](Advanced-Item-Display.md)
