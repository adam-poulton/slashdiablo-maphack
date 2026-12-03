# What BH's tools keep is in a folder of its own

Each tool keeps its data in a file of its own in a `BH` folder beside `BH.dll`,
named for the tool: `forge-markers.json`, `race-routes.json` and the rest.
`BH/DataFiles.h` is the list of them, and a new one is added there.

`BH.cfg`, `BH_settings.cfg`, `filters` and `sounds` stay beside the DLL. They are
shipped in the release or filled by the player, and guides and shared configs say
where they are.

## Considered options

One file for everything was rejected. A player hands someone their item rules or
a route without the rest, one broken file stops one tool, and a file is written
whole, so clients saving different things do not wait on each other.

Putting `BH_accounts.json` in the folder was rejected. It holds passwords in plain
text (ADR 0007), and the folder is what a player copies or hands to someone.

## Consequences

Any client of an install can write any of these files at any time. Each is
written through `WholeFile`, under its lock, onto what the file says at that
moment and not what the client last read. A session's log is the exception: only
the client playing the session writes it.
