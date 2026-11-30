# A panel is a tree of containers, and a click is queued

Every panel used to place its own controls: a function that took the tab's
size and set an x and a y on each hook, from constants that panel had tuned.
Every control tracked the mouse for itself, and a panel learned of a click in
one of three ways, depending on which control it was. A panel is now a tree of
containers that lay their children out, a control's state is asked of one
place, and a click is a function queued and run on the game's own thread.

## Containers, laid out as they are drawn

A `Flexhook` is a row, a column or a stack. Each child says how it shares the
room (a fixed size, a share of what is left, or what it measures) and the
container works out where each goes from the room it is itself given. The
arithmetic is one pure solver with tests, where it was a copy in every panel.

The tree is laid out again every frame, as it is drawn. That is cheap at the
size of these windows, and it is what removes a whole class of bug: nothing
has to say that a label changed, a child was hidden or the window was resized,
because the next frame is laid out to whatever is true. The frame is also the
one place text may be measured, the game's font calls being the draw thread's.

A child that is put away takes no room. That is how a panel shows one of two
things in the same place, where it used to place both and switch one off.

A panel that has to read where something went before the frame is drawn asks
the tree to lay itself out there and then. The Forge's Items tab does, since
it still places its own controls inside the frame the containers give it.

A grid was considered and is not there: every panel so far is rows in columns,
and a label column shared down a form is a fixed width given to each row.

## Responsive means the rules follow the room

A window can be dragged to any size above the least its tree can be laid out
in. There are no breakpoints. Where a panel changes shape with its width, as
the Codex does when it docks its description beside the list, that is one rule
in that panel.

## A click is queued

A hook is given a function to run when it is clicked. The function is not run
where the click is seen, which is inside the game's window procedure: it is
queued, and the queue is run once a frame on the game loop, and from the
menus' draw where there is no loop.

Game memory, patches and per-game state are touched on the game loop and
nowhere else, and a click handler nearly always wants one of them. Queued, a
handler may do anything the loop may, including destroying the control it was
clicked on: an event whose hook is gone by then is dropped.

The cost is a frame between the click and what it does, which nobody can see.

## State is asked of one place

Whether a control is under the mouse, held, focused by the keyboard or
switched off is answered by `Hook`. A control draws itself from those four
answers. Before, a button under another window lit up as the mouse passed over
it, because each control asked the mouse directly and none of them knew what
was in front of it.

## One layer for what is drawn over a window

A dropdown's list, the colour picker, a menu and a dialog are each an overlay,
and one registry knows which are up. It draws them last, offers them input
first, hides what they cover from the mouse, and sends the one in front away
at a press elsewhere or at Escape. Each of those had been done separately, and
slightly differently, by each thing that hung over a window.

## What is not finished

- Some panels still ask a control each frame whether it was clicked. The
  handlers and the asking both work, and new code uses the handlers.
- The Forge's Items tab places its own controls.
- A list is not a stop for the Tab key, and Escape in a window with a text box
  in hand still leaves the box and closes the window in one press.
