# A scenario finds what it acts on by what BH drew

A scenario (ADR 0013) used to name pixels: it clicked `460,22`, and checked that
a text lay `inside` a rectangle drawn around where it happened to be. While BH's
windows change from one week to the next, almost none of those pixels are what a
scenario is about. A window made taller moved the `+ Rule` click; a preview row
padded by 8 pixels moved the zoom button's; fields aligned into columns meant
every `inside` around them was written again; and a check of the preview's
zoom said "2x" because an earlier step had left it there. Each change to a
window cost a pass over its scenario, and the scenarios came to say less of the
change than of the pixels it moved.

## What is drawn is found by what it is, and placed by its neighbours

The draw log already said what every text and box was. A check's selector now
says where an item stands against other items: `below` its label, in the
`row_of` another, with the `same_left` edge as the field above, `set_in_from`
its heading. Each relation takes a selector of its own, and holds when any item
that selector picks stands that way, never the item against itself. A
`tolerance` lets edges be a few pixels out where that is the claim.

A claim such as "the second field of every such row starts in the one column"
is then written as that, and holds whatever the column's x is, while a field a
pixel out of the column fails it.

## An action is aimed at an item

An action in a `do` can name a selector instead of a pixel. When the step
reaches it, the harness reads a fresh draw log, waits until exactly one item
matches, and acts on the middle of it. Finding none or more than one ends the
run with the frame's draw log kept, since a click that lands on the wrong thing
fails much later and far from its cause.

## BH logs icons and windows, in the agent build

Some things a scenario must act on have no text: a close cross, a chevron, the
resize grip. The agent build logs each `Icons::Draw` as an `icon` by its name,
and each open window as a `window` by its title, over the whole of it. Nothing
else is logged for this: controls in general were considered, but a list's rows
are not controls, and what a control is would have to be agreed between every
control and the harness.

## What one step leaves is kept by name

A check can keep the one item it found `"as"` a name, and a later relation can
take `{"ref": NAME}` for it, with `same_text` to compare what it read. A
scenario that carries state from one step to another then says so, and a name
used before it is kept, or kept twice, is refused before the game starts.

## Considered options

Named anchors declared at the top of a scenario, and sizes relative to the
window, were considered. Anchors are a second way to say what a relation says
already. Window-relative sizes still put a number where the claim is about a
neighbour, and still move when padding does.

A centring relation ("in the middle of the editor's column") was left out. No
drawn item spans the column to centre against, and adding one to the log for a
single check was not worth it: that check says the text is in the column, under
its heading and above its footer.

## Consequences

`inside` and `rect` stay, for a place the canvas fixes (a HUD's position on the
screen) and for when the pixels are the claim. A `"count": 0` check is written
with fields only: a relation whose other item is gone matches nothing, so such
a check would pass whether or not its subject was drawn. A report outlines what
a check measured against in cyan, beside its matches in magenta and its near
misses in yellow, and says what each aimed action found and where it went.
