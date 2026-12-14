"""What a recording of the frames a game presented shows, cut into spans of
one picture each. A recording is what the driver's FrameRecorder writes
(BH/Modules/AgentDriver/FrameRecorder.h) and `bhctl record` reads: every frame
with the milliseconds the renderer began presenting it at, how long reading it
back held the renderer up, its size and what was measured of it, the input the
game was given, and when the recording ended."""

# A frame whose mean difference from the one before, 0 to 255 in each channel,
# is at least this shows another picture: the game's own animation, the weather
# and the cursor stay well under it, and a change of scene is well over it.
CUT = 10
# A frame with at least this share of black pixels is black.
BLACK = 0.999


def kept(frame):
    """Whether the recording has the frame's pixels, and so its measurements."""
    return not frame.get("dropped")


def black(frame):
    return frame["dark"] >= BLACK


def starts_span(frame, before):
    """Whether a frame shows another picture from the one before it. A frame
    with nothing to compare against, the first, one after a frame kept without
    its pixels, or one of another size, starts one too, and so does one that
    turns black or stops being black: a screen that is nearly all black, as the
    loading screen is, differs from all black by less than CUT."""
    if not kept(frame):
        return False
    if frame.get("change", CUT) >= CUT:
        return True
    return before is not None and kept(before) and black(frame) != black(before)


def spans(recording):
    """The recording as what the screen showed, in order: each span a run of
    frames each like the one before. A span says when its first frame was
    presented, when the next span's was or the recording ended, how many
    frames it has and how many of them were kept without their pixels, the
    longest the screen went between two presents while it was up, the first
    and last frames it has pixels of, and of the first the mean colour as
    [r, g, b], its share of black pixels and whether it is black."""
    frames = recording["frames"]
    runs = []
    for index, frame in enumerate(frames):
        if not runs or starts_span(frame, frames[index - 1]):
            runs.append([])
        runs[-1].append(index)

    found = []
    for number, indexes in enumerate(runs):
        end = frames[runs[number + 1][0]]["ms"] if number + 1 < len(runs) else recording["ms"]
        times = [frames[i]["ms"] for i in indexes] + [end]
        pictured = [i for i in indexes if kept(frames[i])]
        span = {"start": times[0], "end": end, "frames": len(indexes),
                "dropped": len(indexes) - len(pictured),
                "longest_wait": round(max(b - a for a, b in zip(times, times[1:])), 2),
                "first": pictured[0] if pictured else None, "last": pictured[-1] if pictured else None}
        if pictured:
            first = frames[pictured[0]]
            span.update(mean=first["mean"], dark=first["dark"], black=black(first))
        found.append(span)
    return found
