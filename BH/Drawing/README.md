# BH's interface system

How BH's windows are built: what they are drawn in, what they are made of, how
a panel is laid out, and how a click gets from the mouse to your code. For
whoever adds a window or a control. ADR 0016 says why the windows look as they
do, ADR 0017 why they are laid out and answered as they are, and ADR 0018 what
can be drawn see-through.

Everything here is drawn every frame from the game's own primitives: a filled
rectangle in a colour of the game's palette, a line, text in one of the game's
fonts, and the game's picture of an item. There is no clipping, but for such a
picture, and no font but the game's. A rectangle can
be drawn a quarter, a half or three quarters opaque, and a line at any opacity
(`Opacity/Opacity.h`). The system is shaped to that.

## Tiers

| Folder | What is in it |
|---|---|
| `Tokens/` | Every colour, text role, font, step of spacing and standard height, said once |
| `Atoms/` | What draws one thing: `Boxhook`, `Linehook`, `Framehook`, `Texthook`, `Icons`, `Iconhook`, `ItemImage`, `MonsterSprite` and `GroundSprite` (in `UnitSprite/`), `MapScene`, `Dividerhook`, `Badgehook`, `Scrollbar` |
| `Molecules/` | One control: `Buttonhook`, `Checkhook`, `Togglehook`, `Inputhook`, `Keyhook`, `Combohook`, `MultiCombohook`, `Sliderhook`, `Tabhook`, `Segmentedhook`, `Radiohook`, `Fieldhook`, `Progresshook`, `Bannerhook`, `Emptyhook`, `Paragraphhook`, `Tooltiphook`, `Sectionhook` |
| `Organisms/` | Several controls working as one: `Listhook`, `Tablehook`, `Scrollhook`, `Colorhook`, `MapIconhook`, `Menuhook`, `Dialoghook`, `Toasthook`, `Completionhook` |
| `Layout/` | `Flexhook`, the container, the solver under it, `Foldhook`, a column that folds away, and `Columns.h`, which cuts a width into columns |
| `Motion/` | `Tween`, `Fold`, and the switch that turns motion off |
| `Opacity/` | What an opacity is drawn as, for a line and for a box |
| `UI/` | The window, its tabs and its chrome |

`Hook.h` is the base of all of it, `Overlay.h` is the layer drawn over a
window, `GroupStyle.h` is the look of a heading that folds, and `ListTree.h`
is which rows of a list that nests are shown.

A class keeps the `hook` suffix whatever tier it is in.

## Tokens

`Tokens/Tokens.h`. A control asks for the part something plays, never for a
palette index or a number of pixels of its own.

- `Tokens::Fill`: what a box or a line is drawn in. `Base` is a window's
  panel, `Raised` what stands over it, `Hover` and `Band` what is under the
  mouse and what is chosen, `Rule` and `Edge` the lines, `Accent` the one
  accent, `Danger`, `Warning` and `Success` what they say.
- `Tokens::Text`: what text is drawn in. `Body`, `Muted`, `Label` and `Value`
  are read. `Action` is clicked, and is the only gold text there is.
- `Tokens::Type`: `Body` and `Caption`, two of the game's fonts.
- `Tokens::Space`: `XXS` 2, `XS` 4, `S` 6, `M` 8, `L` 12, `XL` 16. Every gap
  and every padding is one of these.
- `Tokens::Size`: how tall a control and a row are. `Control` on a row beside
  other controls, `ControlTall` standing on its own, and `ControlIcon` for a
  box whose text an icon goes ahead of, such as the map icon dropdown, so the
  icon has room round it. A list row carrying an icon is `RowIcon`.

Rules:

- No palette index and no `TextColor` literal outside `Tokens.h`. A colour that
  is data, such as an item's rarity or a marker's own colour, is not a token.
- A gap that is not on the scale needs a reason, said in a comment beside it.
- To retune the look, change `Tokens.h`. Nothing else should have to change.

## Laying a panel out

A panel is a tree of `Flexhook` containers. Nothing in a panel works out where
anything goes.

```cpp
typedef Flexhook::Rule Rule;

root = new Flexhook(tab, Flexhook::Column);
root->SetPadding(UI_CONTENT_MARGIN, 0, UI_CONTENT_MARGIN, Tokens::Space::S);

list = root->Add(new Listhook(root->GetContent(), 0, 0, 0, 0), Rule::Grow());
root->AddSpace(Tokens::Space::S);
root->AddDivider();
root->AddSpace(Tokens::Space::S);

Flexhook* actions = root->Add(new Flexhook(root->GetContent(), Flexhook::Row),
    Rule::Fixed(Tokens::Size::Control));
actions->SetAlign(Flex::AlignCenter);
actions->AddSpace(0, 1);    // takes what is left, so the button is at the far end
done = actions->Add(new Buttonhook(actions->GetContent(), 0, 0, Tokens::Size::Control,
    std::string("Done")));
done->SetVariant(Buttonhook::Primary);
```

and once a frame, from the panel's `OnDraw`:

```cpp
root->Resize(tab->GetXSize(), tab->GetYSize());
```

- A child is built into the container's `GetContent()` and then handed to
  `Add()`, in the order it is to be laid. The container owns it.
- A `Row` lays side by side, a `Column` one under another, a `Stack` all in the
  same place.
- A `Rule` says how a child shares the room: `Fixed(size)`, `Grow(weight,
  least)`, and with `shrink` and `least` set, a child that gives width up when
  the row runs short. `AtMost(size)` caps one that grows. With no rule a child
  is as big as it measures, and with `Kept()` as big as its owner last made it.
- A row puts every child's text on one line, whatever each draws round its
  text. `SetAlign` changes that; `SetTextLine` holds the line at a depth, for
  rows that have to match rows something else lays out.
- `SetActive(false)` on a child takes it out of the layout, and the rest close
  up over it. That is how a panel shows one thing or another in the same
  place. A row that must not change height as its contents come and go is
  given a `Fixed` rule.
- `SetSurface(fill, edge)` draws the container as a surface behind its
  children: a card, or the band behind the row the keyboard is on.
- The tree is laid again every frame as it is drawn, so nothing has to say
  that a label changed. A panel that has to read where a child went before the
  frame is drawn calls `LayOut()` on the root first.
- A responsive panel is one whose rules follow the room: the Codex puts its
  description pane away below a width, and the list takes the room. A form goes
  to two columns where two fit, not at a width picked by eye: `Columns.h` works
  out where from what the fields need, and is tested without a game. The Forge's
  `FieldPairs`, `MapIconhook` and the Settings panel are the worked examples.
- A list beside an editor takes a share of the width between a least and a most
  (`Columns::Side`), so the line between them stays put as tabs are turned.
- `SetWrap(true, lineHeight)` makes a row put its children on a further line
  where they do not all fit on one: two fields given `Grow(1, least)` sit side
  by side in a wide panel and one under the other in a narrow one. Such a row
  is as tall as its lines come to in the width it has, which a column works out
  for itself and `GetHeightFor(width)` answers for anything else that lays the
  row out.

Text is measured only on the thread that draws. Build a panel's hooks in its
constructor without asking the game how wide anything is, and do whatever
measures (a list's columns, a width worked out from labels) on the first draw.

Inside a `Scrollhook` a row is the unit of scrolling, so each row is a
container of its own, handed to the box with `AddToRow`. The Settings panel
and the Forge's `FormPage` are the worked examples: `FormPage` is a page of
rows that are made once and given again, in order, whenever what is shown
changes, each as tall as it comes to in the page's width. A hook taller than a
row that is not made of rows, as `MapIconhook` is, is `Banded`: it says how
tall each band of it is and shows the bands it is told to, and goes in with
`AddBanded`. Two columns whose lines differ in height scroll in one box where its
rows are cut at every line's edge and each line goes in with `AddAcross`, as the
Settings panel lays a wide page. A scrolling box that is one part of a tab is given its room by an
empty container: the tab is laid out with `LayOut()`, and the box is told where
that container came to.

## Buttons and actions

`Buttonhook` has four variants, and what a button is for decides which:

- `Primary`: filled in the accent. The one action a view is for. At most one
  showing at a time.
- `Secondary`: edged. Every other action.
- `Tertiary`: a label and nothing else, for an action among text.
- `Danger`: edged and lettered in red, for an action that destroys something.

A square button carries an icon from `Icons` in place of a label.

### Where the buttons go

Buttons that finish a view stand in a row at its far end, against the right
edge. The way forward is last:

```
                              [ Cancel ]  [ Done ]
```

- The `Primary` is the last button, at the far right. A `Danger` confirm, as
  in a dialog that deletes, takes the same place.
- Every other action goes ahead of it, the one that backs out (`Cancel`)
  nearest. Of two buttons that undo each other, such as the Race window's
  `Stop` and `Start`, the one that moves on is last.
- `Tokens::Space::S` between two buttons of a row.
- In an overlay that has to be answered (a dialog, the colour picker), Enter
  does what the last button does and Escape what `Cancel` does.
- Tab walks a row left to right, so a panel builds its buttons in the order
  they are drawn.
- A row whose buttons take turns, as the accounts panel's `Save this account`
  and `Done` do, keeps whichever is showing at the far end.
- A second way to go ahead, as `Discard` is beside `Save changes`, goes first
  in the row, with `Cancel` between the two, and is a `Danger` where it throws
  something away.
- A button that acts on one thing beside it, such as a row's remove icon or a
  `Save` at the end of a name box, is not a row of actions and stands where it
  acts.

`Dialoghook`, the colour picker and the Race window are drawn this way; a new
view follows them. The Gallery's `More` tab lays the four variants side by side
to show them, and is not a row of actions.

A run of small actions on one line (`New`, `Copy`, `Edit`, `Delete`) is
`Texthook`s in `Tokens::Text::Action` with `SetOnClick`. Anything that cannot
be undone asks first, in a `Dialoghook`.

## States

Every control is drawn from the same four states, which `Hook` answers:
`IsHovered()`, `IsPressed()`, `IsFocusMarked()` and `IsEnabled()`. A control
does not track the mouse for itself. Under the mouse it lifts a tone, held it
darkens, with the keyboard on it it is edged in the accent, and switched off it
is grey and answers nothing. `SetEnabled(false)` on a container switches off all
that is in it, and each control in it is as it was once the container is on again.

What is locked against changes is shown and not hidden: its controls are switched
off, a `Bannerhook` in the `Info` tone says that it is locked and what unlocks it,
and its row in a list has the `lock` icon where the handle would be
(`RowCarry::DrawLock`). The Forge's rules are the worked example.

## Groups that fold

A heading that folds away what is under it looks the same wherever it is,
because it is drawn as `GroupStyle.h` says: an arrow in the marker colour, the
label in `Tokens::Text::Heading`, and while it is folded how many rows it
hides.

A part of a form folds under a `Sectionhook`, the same heading with a line from it
to the far edge and no count, since what it hides is controls. Its panel holds a
`Fold`, gives it to the heading and to the `Foldhook` the part is laid in, and what
is under the part slides as it opens and shuts. In a Forge page the rows go between
`FormPage::BeginPart` and `EndPart` in place of a `Foldhook`. A part that is
partly open shows the rows of it that are whole (`WholeRows.h`), as nothing can be
clipped. `MarkerPanel::AddSection` is the worked example.

A list whose groups nest, groups in groups, as the Forge's list does:

- puts a group's arrow in the column its rows put their icon in, so a group's
  name starts where its rows' names would;
- steps each depth in by `UI_GROUP_NEST_STEP`;
- draws a guide down from an open group's arrow, beside everything under it,
  lit for the group holding the row in hand;
- folds and opens a group when its arrow is clicked or the left and right
  arrows are pressed, and picks it when its name is clicked. The left arrow on
  a row goes up to its group, and the right arrow on an open group goes down
  to its first row.

`ListTree.h` works out which of such a list's rows are shown, from the folds
or from a search: a search keeps the rows that hold it, the groups they are
in, and everything under a group that holds it, and holds every group open
until it is cleared. It is pure, and tested.

The Forge's rules are also narrowed by whether they are in use, with
`MarkerListhook::SetShowing`. That leaves the rules that are and the groups they
are in, which fold as ever and count what is left in them. A row that is switched
while it is picked stays until another is, which the panel asks for with
`KeepShown`, and one taken out gives way to one that is shown (`GetNeighbour`).

## Tables

A `Tablehook` is for rows that are read across and compared with one another:
several things said of each of many. A `Listhook` is for rows that are picked,
with what is picked described somewhere else. Where both are wanted, several
things said of each row and one of them described beside it, it is a table whose
rows are picked. The Codex's Affixes tab is the worked example of a table that
is only read, its Uniques, Sets, Recipes and Bases tabs of one whose rows are
picked under headings that fold, and its Monsters and Areas tabs of a list.

```cpp
std::vector<TableColumn> columns;
columns.push_back(TableColumn("Name", 0).Sorting());
columns.push_back(TableColumn("Rolls on", 150, 1).Sorting().Wrapping());
columns.push_back(TableColumn("Magic only", 0).Aligned(Center).Sorting());
columns.push_back(TableColumn("Level", 0, 0, Tokens::Text::Value).Aligned(Right).Sorting());
table->SetColumns(columns);
```

- A column is given its least width and a weight. What the columns do not need
  goes to the ones with a weight, so the columns of words take the room and a
  column of figures keeps its own. A column is never narrower than its heading,
  so a least of 0 is "as wide as the heading". A column whose cells must not be
  cut is given the width of the widest of them, measured with
  `Tablehook::WidthOf` over every row it will ever hold and not only the ones
  a search leaves, so that the columns do not move as the rows change.
- A cell is a line of text, or several. In a column that is `Wrapping()` a line
  too long for it goes on to the next line, and elsewhere it is cut short.
  `Wrapping(4)` cuts it short after four lines, for words of any length that are
  shown in full somewhere else. A row is as tall as its tallest cell, and has a
  rule under it.
- A heading in gold is `Sorting()`: a click sorts by it upwards, again
  downwards, and a third time puts the rows back as they were given. The
  heading sorted by is white, with an arrow in the accent. A cell that is
  `Numbered()` is sorted by its number and not by how it is spelled.
- A cell that is `Marked()` draws an icon in place of its words: a tick down a
  column that is yes or no. Number such cells so that the column sorts both
  ways.
- A cell that is `Ticked()` is a tick box, in a column at least `CHECK_BOX_SIZE`
  wide. It is clicked apart from its row: the click neither picks the row nor
  clicks it, so a row can be read without changing what is ticked. Space ticks
  the row picked. `SetOnTicked` is told which row, and the panel, which holds
  what is ticked, answers with `SetRowTicked`. A row that cannot be ticked is
  given a plain empty cell and has no box, and one whose tick is only to be read
  is `Fixed()`, which greys the box. The Forge's import page is the worked example.
- Rows lift under the mouse only once `SetOnRowClicked` is given a handler or
  the table is `SetSelects(true)`. A table that is only read does not offer to
  be clicked.
- `SetSelects(true)` has a click pick a row, which keeps a band and an accent at
  its near edge until another is picked or it is clicked again. `GetSelectedRow`
  and `GetHoveredRow` say which, as the place the row was given in whatever
  order it is shown, and the panel's `OnKey` hands the arrows, the page keys,
  Home and End to `SelectKey`. `SetRowAction` puts one icon at the end of the
  row picked, on its first line, as a list has it.
- `SetRows(rows, sections)` puts the rows under headings. A `TableSection` is a
  label and the first row under it, so the rows of a section are given together,
  and `TableRows::Runs` makes the sections from a label for each row. A heading
  looks and folds as a list's group heading does: a click anywhere along it, or
  the left and right arrows with it or one of its rows picked. Sorting orders
  the rows inside each section and leaves the sections where they are. What is
  folded is kept by label, so it outlasts the rows being given again, and
  `SetFoldingSuspended` holds every section open, with no markers, while a
  search narrows the rows.
- `SetEmptyText` is what the table says in place of its rows while it has none.
- The table measures text, so its columns and rows are set on the draw thread.

A table is narrowed with controls in a row over it. One of several things that
shut each other out is a `Segmentedhook`. Any number of many is a
`MultiCombohook`: a dropdown whose rows are ticked and cleared, which stays
open until it is clicked away from, and whose box says what is chosen, by name
while that fits and then by how many. Its placeholder is what choosing nothing
means, as in `Any base type`. The panel reads `GetChosen()` as it draws and
fills the table again when that has changed. One with more options than are
worth scrolling through is given `SetSearchable()`: its list opens with the caret
in a search box over the rows, and what is already chosen first.

`TableRows.h` is the arithmetic under it: the order a column puts the rows in,
the sections a label for each row makes, the lines a table is left with once
some are folded, and which lines are whole on screen where each has its own
height. It is pure, and tested.

## Lists whose rows are carried

A row that is dragged looks the same in every list. The row stays in its place as
a placeholder, dimmed on a fill of its own, and no other row moves until it is let
go of. A copy of it goes with the mouse, on a fill the list is seen through. Over a list
that would take it, it is as wide as that list's rows and in line with them, and
moves only up and down. Over anywhere else it is as wide as what is on it, and is
held where the row was taken hold of. It slides from one to the other. Where it would
land is drawn over its fill in the accent, so the copy never hides it, and nothing is
drawn where letting go would leave the row where it is.

`Listhook::SetDrops` lets a list's rows be held and dragged, and draws a handle
ahead of each to say so. `DropsInOrder` is for a list whose order is the
user's: a line is drawn between the rows it would land between, and Ctrl with the
up and down arrows moves the selected row. `DropsAnywhere` is for one that only
holds what is not in the other: it is edged in the accent as a whole. `SetDropsTo`
names the other lists a row can be let go of over.

- What is on the copy is every column but those whose `ListColumn::carried` is off.
  Turn it off for a description at the end of a row, as the Session window's HUD tab
  and the Race window do, so that only the name is carried.
- The list moves nothing itself. It tells `SetOnRowDropped` which row it was,
  the list it was let go of over and its place there, counted as it is once the
  row has landed; whoever owns the rows moves it and gives the lists their rows.
- `SetRowAction` puts one icon at the end of the selected row for what dragging
  it away would do, such as a cross to take it out or a plus to add it. Switch it
  off with `SetRowActionOffered` while it cannot be done.
- A list whose rows are only read can have one for the one thing there is to do
  with a row, as the Codex's plus starts a Forge rule from it.
- What can be dragged is not explained in words, and has no `Move up` and
  `Move down` beside it.

- A list with headings can be `DropsAnywhere`, as the Race window's is of the
  splits there are to add. Its headings are not carried.

The Forge's list, whose groups nest, carries the rows given as `Movable()`. A row is
dragged by its handle only, which is drawn while the mouse is on the row and lit
while it is on the handle. The handle's column is kept clear the rest of the time,
so no name moves, and answers from the edge of the list. There are no handles while
the list is searched or narrowed, as the rows between are not all there. Its
line is stepped in as the row would be, and a folded group the row would go into
is edged instead. A row goes to any group as deep as its own, and a group takes
what is under it along, which is part of the placeholder. The panel asks
`TakeMove` as it draws, and moves what it was told.

- A row given as `Removable()` has the same cross while it is the one picked, and
  `Delete` does what the cross does. The panel asks `TakeRemove`, and where what
  goes with it cannot be had back it asks in a dialog first.
- A row given as `Switched()` is turned on and off by the space bar. The name of a
  row that is off is dimmed, and so is one whose group is off, which keeps what it is
  set to. Nothing on the row switches it: the panel has a switch beside the name of
  the one picked. The panel asks `TakeSwitch`.
- A row given as `Named()` is renamed in a box over its name, on a double click or
  by `Rename`. Enter or a click elsewhere keeps what is typed and Escape leaves it.
  The panel asks `TakeRename`.
- A list that `SetHasMenus()` picks the row under a right click and reports it. The
  panel asks `TakeMenu` and opens its menu there with `OpenRowMenu`. Everything in
  the menu can be done some other way as well, since nothing on a row says that it
  has one.
- The end of a row is for what acts on it, so how a row is set is never said there.

`ListDrag.h` works out where a row would land in either kind of list. It is pure,
and tested. `RowCarry.h` has what they share: the handle, the placeholder, the copy
in the mouse's hand, the line, and how far the mouse moves before a press is a drag. `RowAction.h` has the
icon at the end of the selected row. Copy the HUD tab of
the Session window (`HudPanel`) for two lists, and the Forge's `MonsterPanel` for
the one that nests. The Gallery's `Lists` tab shows both.

## Clicks and other events

- `SetOnClick(std::function<void()>)` on any hook. It runs once for each click,
  which is a press and a release on the same hook.
- An open window, and anything hanging over one, takes every click and turn of
  the wheel over it, whether or not a control there answers it, so nothing
  reaches the game or a module's `OnLeftClick` or `OnRightClick` through it. The
  game still sees the release of every press it saw.
- Nor does the game hover anything through one: no item, unit, button or tooltip
  behind it is under the cursor. A module that hovers something it draws on the
  screen itself asks `UI::HasMouse` first.
- A list reports a row with `SetOnRowClicked` and `SetOnRowRightClicked`, a
  text box Enter with `SetOnSubmit`.
- A handler does not run where the click was seen. It is queued and run by
  `Hook::DeliverEvents()`, once a frame on the game's own thread, so a handler
  may touch game memory, read a file or rebuild the list it was clicked in.
- A hook queues something of its own with `Post()`. An event whose hook has
  been destroyed is dropped.

No control can be asked whether it was clicked: a handler is the only way to
hear of it. A panel whose own draw has to act on a click at a set point, after
it has brought its rows up to date, has its handler note the click in a member
and acts on that as it draws.

## Over a window

Whatever is drawn over a window is an `Overlay`: a dropdown's list, the colour
picker, a `Menuhook`, a `Dialoghook`. The layer draws it last, offers it input
first, hides what is under it from the mouse, and sends it away at a press
anywhere else or at Escape, which undoes one thing a press. A modal one takes
every click and key while it is up.

- `Menuhook`: a short list of things to do. `Open` puts it at a point, for a
  right click; `OpenBy` puts it under the button or link it was asked for
  from, or over it where the screen has no room under. A row can name
  the hotkey that does the same thing (`MenuItem::hotkey`). One that is
  `Divided()` has a line over it, for one of another sort from those ahead.
  One that is `Opening()` a list of options has a caret at its end and opens a
  submenu of them as the mouse reaches it, under a search with the caret
  already in it. What picking an option does is given with the options.
- `Dialoghook`: a question that has to be answered, in the middle of the
  screen with everything behind it dimmed. `Ask` has `Cancel` and the button
  that goes ahead. `AskEither` has a second way to go ahead as well, ahead of
  `Cancel`, as a window shut with changes unsaved asks `Discard`, `Cancel` or
  `Save changes`. `Warn` is there to stop a mistake: Enter presses `Cancel`,
  and the button that goes ahead is in red before it. Where there is something to
  put right first, `AskEither` gives Enter to that, as the Forge does with
  `Go to rule` when a save would hide valuable items. A `\n` in the question
  starts a new line, and a `\t` after it makes that line one of a list, with a
  dash.
- `Toasthook::Show(text)`: a line that says something was done, and goes away
  by itself.
- `Tooltiphook`: what something is, over it, while the mouse rests there. One
  that describes an item is black, as the game's own is:
  `SetFill(Tokens::Fill::Base)`. Given an `ItemImage` with its lines, it draws
  the picture over them where the screen is tall enough for both.
- `Completionhook`: what a word being typed in a text box could be, hung
  under the box from where the word starts, as the Forge offers a label's
  tokens. It is built with the box and a source that says, from the text and
  the caret, what run of the text is being typed and what it could be.

A menu and a dialog belong to a screen, not to a window, so they are made with
the screen their window is drawn on (`ui->GetVisibility()`).

## The keyboard

With a BH window in front, Tab and Shift+Tab move between its controls,
Enter or Space clicks the one the keyboard is on, and the arrows work inside
a list, a strip of tabs, a slider, a dropdown and a menu. A control takes part
by answering `IsFocusable()`, and handles its own keys in `OnFocusKey()`. One
that draws its own mark, as a text box draws its caret, says so with
`MarksOwnFocus()`.

Escape undoes one thing a press: the overlay in front, then the caret in a
text box, then the window. A box given the caret by its window, as a search
box is when the window opens, is told so with `Disengage()`, and does not
cost a press until it is clicked into or typed in.

## Motion

`Tween` moves a position or a size toward where it should be, in at most 120
milliseconds: a switch's knob, the mark under a tab, a toast rising, a part of a
form folding, the copy of a row fitting itself to the list it is carried over. Colour
does not fade. Everything else answers on the frame the input arrives.
`Toward` is for where it is sent, and `Follow` for where its place has moved
to, as a tab's does while its window is resized, so a resize is never seen as
a slide. `Window animations` in the settings turns all of it off, and a `Tween` then
jumps.

## Windows and panels

A window is a `WindowModule` (`BH/Modules/Window/`): it makes its `UI` with
`CreateTool` and adds a `UIPanel` for each tab. A window made with `CreateTool`
is listed in the menu of the `Tools` button by its title and draws nothing
while it is closed, so a new tool takes up no more of the screen. `CreateUI` is
for a window that is not one of the tools: it has a bar of its own while it is
closed, as `Settings` does, or neither a bar nor a row in the menu. A panel
builds its tree into its `tab`, resizes the root in `OnDraw`, and answers
`GetStatus()` for the footer and `Search()` for the window's search box.
`GetMinWidth()` and `GetMinHeight()` say the least the window can be dragged
to.

### The footer

The window draws it, the same in every window, and it is one height whatever is
in it, so nothing moves as things come and go.

- On the left is what the window says of itself, as the settings window does its
  version, and then the panel's `GetStatus()`, cut short where it does not fit.
- At the far end, once something has been changed, is what was: a green tick,
  `Settings updated` and a `Revert changes` button, which puts it back as it was
  when the window opened.
- A window that changes settings says which with `SetEdits`. The rest is done for
  it: they are remembered as it opens, compared while it is open and written to
  their files as it closes. A change is in force as soon as it is made, so nothing
  is written while the window is open.
- A window that changes something else answers `GetUpdated()` and
  `RevertUpdates()`.
- A window whose changes wait to be saved, as the Forge's do, calls
  `EnableFooterSave` on its `UI`. What `GetUpdated()` answers is then beside a
  warning mark in place of the tick, and the buttons are `Discard`, which calls
  `RevertUpdates()`, and `Save changes`. Its changes are still in force as they
  are made, and are written only by `Save changes`.
- Such a window answers `MayClose()` with false while something is unsaved. The
  window then stays open, asks `Discard`, `Cancel` or `Save changes` in a
  `Dialoghook` as it next draws, and puts itself away once it is answered.
  `MayClose()` is asked however the window is put away: its button, a right
  click on its bar, Escape or its key.
- A window has one row of buttons, and it is the footer's. A draft, which is
  something just made or being changed that can still be backed out of, takes
  the far end of the footer while it is in hand, as a new rule, tier or name
  part in the Forge, a line pasted there from `BH.cfg` and a route being
  changed in the Race window do. `EnableFooterInHand` gives its two buttons, which are `Discard` and then
  the `Primary`, `Confirm`, in every window. `SetFooterInHand` names the draft
  (`New rule`, `Editing route`) each frame there is one, and says whether each
  button can be used. What the footer says was changed, and its buttons, are
  back once the draft is confirmed, discarded or left for another. A page that
  holds a draft has no `Cancel` or `Done` of its own.

### Saying that something is wrong

- What is true of a whole tab, such as a setting that keeps all of it from being
  used, is said in the footer. The footer does not explain the controls or
  describe what is picked.
- What keeps the one in hand from having any effect is said beside it, in a
  `Bannerhook` in its `Warning` tone under its name. Put it under the control that
  brings it, so the control stays under the mouse, as the Forge does for a rule
  that is on in a group that is off.
- What is wrong with one field is said on the line under that field.
- Why something asked for was not done, such as a form that could not be
  submitted, is said in a `Bannerhook` in its `Danger` tone over the buttons it
  was asked for with. Once it is up it follows what is put right.

A text box whose text is worth seeing whole, such as a pasted line, wraps and
grows to hold it with `Inputhook::SetWraps(lines)`, and scrolls past that many.
Give it a row that is as tall as what is in it.

## Seeing your work

The agent build (`/p:BHAgent=true`) has two windows no player sees:

- `.gallery` opens every control in every state, the tokens and the
  containers, on one window.
- `.accountspreview` opens the accounts panel, which is otherwise only on the
  login screen, over made up accounts. `.accountspreview NAME PASSWORD` stands in
  for what would be typed into the game's own boxes.

To drive a window and look at it, write a scenario in a scratch folder that opens
it and takes a `shot` of each state you changed, as the `run-game` skill says. It
is not kept: `AgentHarness/scenarios/` is not for how a window looks (ADR 0021).
For a change that is meant to leave what a window draws alone, a scenario can
record a baseline of everything drawn in it before the change and compare after:
the harness's README says how.

## Not on containers yet

- `MapIconhook` and `Colorhook` lay their own insides out.
- The HUDs (`PlacedHud`, `StatsDisplay`) are drawn directly, not built from
  hooks.
