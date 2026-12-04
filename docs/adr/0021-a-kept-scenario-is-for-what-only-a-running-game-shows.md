# A kept scenario is for what only a running game shows

`AgentHarness/scenarios/` holds a scenario only when a player would lose what it
checks without noticing, and `BHTests` cannot reach it: BH loading and opening its
windows, the packet hook and the item filter on a real drop, a rule or a run
carrying from one game to the next, a HUD keeping out of the game's way. Each is
short, and says nothing of how a window is laid out, worded or coloured.

Any other scenario is written for the change in hand, in a scratch folder, and
not kept.

## Why

There was once a scenario for every window, 19 in all, with 578 checks between
them. They took 13 minutes to run. Of 459 runs whose reports were kept, 33 did not
pass. 18 of those were put right by editing the scenario, and none was clearly a
check that had been there a while finding something broken. Nearly every change to
a window also changed its scenario, and the gallery's was edited in 19 commits.

## Considered options

Making the scenarios less tied to layout was tried first (ADR 0019). It made each
edit smaller, but a check of what a window shows still has to change when what the
window shows is meant to.

Running them in CI was left out. They need the game's files, which the repository
does not have.

## Consequences

Nothing kept checks that a window's controls are wired to what they change. That is
looked at when the window changes, and the logic under the controls belongs in
`BHTests`.

The kept scenarios run together in under a minute, three games at a time, so they
are run before a change to BH is finished. One that fails is a regression until
shown otherwise.
