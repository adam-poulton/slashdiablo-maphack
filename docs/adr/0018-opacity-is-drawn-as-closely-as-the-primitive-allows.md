# Opacity is drawn as closely as the primitive allows

A colour the player chooses (a range ring, a missile, a marker's fill, a shop
tint) can be drawn see-through. Its opacity is a whole percentage kept beside
the colour, and chosen in the colour picker. How finely it can be chosen
depends on what the colour is drawn as.

## What the game's primitives can do

Measured from the 1.13c D2Glide, D2DDraw and D2gfx binaries, and from the D2GL
fork's source:

- `D2GFX_DrawLine` (D2gfx ordinal 10010) hands its last argument to the
  renderer as an alpha. D2Glide draws `0xFF` opaque and blends anything below
  it as `SRC_ALPHA, ONE_MINUS_SRC_ALPHA`, with the byte as the constant
  colour's alpha. D2GL does the same. A line can be drawn at any of 256 levels.
- `D2GFX_DrawRectangle` (ordinal 10014) turns its mode into an alpha: mode 0 is
  `0x40`, 1 is `0x80`, 2 is `0xC0`, and anything else is opaque. A box can be a
  quarter, a half or three quarters opaque, and nothing between. `BoxTrans`
  names those modes by how much shows through, so `BTThreeFourths` is the one a
  quarter opaque.
- D2DDraw draws a line itself, a pixel at a time, and ignores the alpha. Under
  it a see-through line is drawn opaque. So does the GDI renderer, measured in
  the agent harness.
- The renderers do not agree on a line's pixels. D2GL draws one as a quad a
  pixel wide between pixel corners, so a level line leaves out its last pixel
  and a diagonal lands half a pixel off. The GDI renderer steps a line a pixel
  at a time with both ends in, and draws a diagonal's first step twice. A box
  is drawn to the same pixels by all of them.

## A shape is drawn as boxes, and a row as a line only where it blends

A mark, a swatch and a marker's outline are drawn as boxes, so they look the
same under every renderer. A colour that slides smoothly is drawn a row at a
time as lines only under Glide, where a line blends, and each row runs to the
corner past its last pixel, which is where D2GL ends it. Under any other
renderer the line would be drawn opaque anyway, so the row is a box at the
nearest quarter, which is the closest those renderers can draw it.

The Cross is the exception. The game marks players and townsfolk with an X of
its own, twelve lines from a table in D2Client, and a BH cross beside it has to
be the same X. As the renderers do not agree on a line's pixels, only the same
lines can be the same X under all of them, so a Cross that is nothing but a
border a pixel wide is drawn from the game's lines. One with a fill or a wider
border, which the game never draws, is boxes, as a border of lines would not
meet its fill. So is a see-through one where a line cannot be drawn see-through.

## So the slider follows the drawing

A colour drawn as lines slides smoothly, from 10% in steps of 5. A colour drawn
as boxes slides in quarters, so the picker never offers a value the screen
cannot show. A value read from the config is snapped to the nearest one the
colour can be drawn at.

## A colour's default is how it was drawn before

Most colours default to full opacity, and at full opacity every call reaches the
game as it did before opacity existed: a line keeps the `-1` BH always passed,
and a box keeps the mode it was drawn in. The shop highlight and the gamble mark
default to 25%, because they tint a backdrop the game draws a quarter opaque.

## The opacity is kept beside the colour, not in it

A colour stays a palette index. Packing an alpha into its high bits would have
carried the opacity through every copy of a colour for free, and broken every
place a colour is compared with `MapIcon::NoColor` or checked against the
palette's size.

## What was given up

- A box between the quarters. A filled shape could be drawn as one line per
  row at any alpha, at the cost of a call per row for every marker on the map.
  The picker's previews do this, since they are drawn once.
- A see-through line under DirectDraw.
