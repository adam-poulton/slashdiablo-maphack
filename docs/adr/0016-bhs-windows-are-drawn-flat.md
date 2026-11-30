# BH's windows are drawn flat

BH's windows were drawn in the game's own ornate frame art, with controls that
each chose their own colours: the same grey was a palette number written out in
a dozen files, gold meant a heading in one panel and something to click in the
next, and a button looked the same whether or not the mouse was on it. The
windows are now flat: a black panel edged in one grey, a title band a tone
lighter, and controls drawn from a small set of named tones. Everything a
window is drawn in is a token, named for the part it plays.

## What the renderer allows decides the look

BH draws with what the game gives it: a rectangle filled in a colour of the
palette, a line, and text in one of the game's fonts. There is no clipping, no
gradient, no blend but the game's handful of fixed ones, and no rounded corner
that is not drawn a pixel at a time. A flat look is the one those primitives
draw well. Depth is said by tone, with what stands on a panel a step lighter
than it and what is in hand a step lighter again, where a shaded or bevelled
look would have to be faked from rectangles.

The frame art was the game's own border, drawn a pixel outside the box it
framed, which kept a window from sitting against the edge of the screen. A flat
window is edged inside its own box and can.

## One accent, and gold text only for what is clicked

The accent is gold, which is the game's own colour for what matters. It marks
what is in force (a ticked box, the tab showing, a slider up to its thumb) and
where the keyboard is. Gold text is kept for what can be clicked. Text that only
names something is silver, and text to read is white.

A filled button is the deeper gold with white lettering. Black on the accent
was tried, and the shadow the game draws under its text made it muddy.

## The tones are from the part of the palette every act shares

The game's palette changes with the act, and a tone picked from a part that
changes would be a different colour in Lut Gholein. Every fill token is an
index from the rows that do not.

## Text stays in the game's body font

The game's formal fonts were tried for titles and were lighter on the panel
than the body font, not heavier. A title is the body font in white on the title
band, which is what sets it apart.

## Tokens are named for the part, not the colour

`Tokens::Fill::Hover`, not a grey. A control asks for what something is, so
everything that is the same thing looks the same, and retuning the look is a
change to one file. A colour that is data, such as an item's rarity or the
colour the player gave a marker, is not a token.

## What was given up

- The windows no longer look like part of the game's own interface. They look
  like BH, in the game's colours.
- Translucent panels. A panel is opaque, since text over the game world is only
  as readable as what happens to be behind it.
- Colour that fades. Without a blend to fade with, a control changes tone on
  the frame the mouse arrives.
