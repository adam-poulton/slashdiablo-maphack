"""Runs a scenario: a sandboxed game driven through a list of steps, with
checks on what it shows, written up as a report that says what every check
found and pictures the ones that fail. The format is in README.md, under
Scenarios.

    python AgentHarness/bhctl.py scenario FILE.json [--out DIR] [--keep]
"""

import hashlib
import json
import math
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import bhctl
import captures
import recording
from bhctl import HarnessError

REPORTS = bhctl.REPO / "AgentHarness" / "reports"
BASELINES = bhctl.REPO / "AgentHarness" / "baseline"
STARTS = ("main_menu", "game")
TOP_FIELDS = {"title", "start", "name", "character", "difficulty", "settings", "renderer", "window", "d2gl",
              "steps"}
CHECK_TIMEOUT_SECONDS = 5
CHECK_RETRY_SECONDS = 0.25
NEAR_MISSES = 5
RELATED_SHOWN = 10
# Items are outlined one pixel outside their rectangle, so the outline never
# covers what it marks: what a check matched in magenta, for a check that
# matched nothing what read most like it in yellow, and what a check measured
# against in cyan.
MATCH_BGRA = b"\xff\x00\xff\xff"
NEAR_BGRA = b"\x00\xff\xff\xff"
RELATED_BGRA = b"\xff\xff\x00\xff"

STEP_KINDS = {
    "do": {"do"},
    "wait": {"wait", "timeout"},
    "check": {"check", "state", "drawn", "item", "baseline", "inside", "count", "hold", "during", "timeout",
              "renderer", "as"},
    "drop": {"drop", "offset"},
    "session": {"session"},
    "shot": {"shot", "crop", "hold", "during"},
    "record": {"record", "seconds", "hold", "during"},
    "drawlog": {"drawlog"},
    "leave": {"leave"},
    "enter": {"enter"},
}
MATCHER_FIELDS = {"kind", "text", "contains", "font", "color", "alpha", "trans", "rect", "inside", "icon", "image",
                  "window"}
DRAWN_KINDS = ("text", "box", "frame", "line", "icon", "image", "window")
# The marks Drawing::Icons draws, as the draw log names them.
ICONS = ("close", "filter", "chevron-down", "chevron-up", "chevron-right", "plus", "minus", "check", "search",
         "grip", "handle", "warning", "lock")
# How an item stands to another, each a test of the item's rectangle against
# the other's, given a tolerance in pixels. What each says is in README.md.
RELATIONS = ("left_of", "right_of", "above", "below", "row_of", "column_of", "within",
             "same_left", "same_right", "same_top", "same_bottom", "set_in_from", "same_text")
SELECTOR_FIELDS = MATCHER_FIELDS | set(RELATIONS) | {"tolerance"}
# What a do step can aim at something drawn, and what each takes besides.
TARGET_ACTIONS = {"click": set(), "rclick": set(), "move": set(), "press": set(), "release": set(),
                  "drag": {"by"}, "wheel": {"notches"}}
# What a do step can aim at an object in the world, {"click": {"object": NAME}}.
OBJECT_ACTIONS = ("click", "rclick", "move")
# How long an action aimed at an object looks for it and walks to it.
OBJECT_TIMEOUT_SECONDS = 30
# The part of the canvas the world is seen through and clicked on: this far in
# from each side, and clear of the control panel along the bottom.
VIEW_MARGIN = 60
VIEW_BOTTOM = 110
# How far across the canvas one click of a walk to an object goes, and the
# longest the character takes to walk it.
WALK_PIXELS = 200
WALK_SECONDS = 3
# How near the character, across the canvas, an object is acted on from: a
# click on one much farther off walks a little way toward it and stops.
REACH_PIXELS = 200
# Turns, in degrees, from the way to an object, for a walk that a unit under the
# mouse or a wall stops.
WALK_TURNS = (0, 30, -30, 60, -60, 90, -90)
# Where around the point an object stands on the mouse goes to find it under the
# mouse: an object is drawn up from where it stands.
HOVER_OFFSETS = ((0, 0), (0, -16), (0, -32), (0, -48), (-16, -16), (16, -16), (0, -64), (0, 16))
# How long the mouse waits at each of them for the game to have the object under it.
HOVER_SECONDS = 0.5
NAME = re.compile(r"[A-Za-z0-9_-]+")
# How long a record step records for unless it says, and the longest it can:
# within the frames a recording takes (bhctl.RECORD_LIMIT_FRAMES) at 60 a second.
RECORD_SECONDS = 3
RECORD_MAX_SECONDS = 30
# What a baseline keeps of an item BH drew: what says how it looks and where.
BASELINE_FIELDS = ("kind", "text", "icon", "image", "window", "rect", "from", "to", "color", "font", "trans", "alpha")
# A line is drawn see-through at an alpha below this, and is logged with one only then.
OPAQUE_ALPHA = 255
ITEM_FIELDS = {"code", "name", "contains", "id"}
DROP_FIELDS = {"packet", "capture", "code", "name", "nth"}


# --- reading a scenario -------------------------------------------------------

def fail(where, message):
    raise HarnessError(f"scenario: {where}: {message}")


def is_rect(value):
    return (isinstance(value, list) and len(value) == 4
            and all(isinstance(v, int) and not isinstance(v, bool) for v in value))


def validate_selector(where, selector, what='"drawn"', related=False):
    """Refuses a selector that cannot be judged: an unknown field, a value of
    the wrong sort, or a ref anywhere but where a relation names what it is
    measured against."""
    if not isinstance(selector, dict) or not selector:
        fail(where, f'{what} is an object of fields to match')
    if "ref" in selector:
        if not related:
            fail(where, f'{what} cannot be a "ref": a kept item is only what a relation is measured against')
        if set(selector) != {"ref"} or not isinstance(selector["ref"], str) or not NAME.fullmatch(selector["ref"]):
            fail(where, '{"ref": NAME} names an item a check kept with "as", and has nothing else')
        return
    for field in selector:
        if field not in SELECTOR_FIELDS:
            fail(where, f'{what} has no field {field!r}; it takes {", ".join(sorted(SELECTOR_FIELDS))}')
    if "kind" in selector and selector["kind"] not in DRAWN_KINDS:
        fail(where, f'"kind" is one of {", ".join(DRAWN_KINDS)}')
    for field in ("text", "contains", "image", "window"):
        if field in selector and not isinstance(selector[field], str):
            fail(where, f'"{field}" is a string')
    if "icon" in selector and selector["icon"] not in ICONS:
        fail(where, f'"icon" is one of {", ".join(ICONS)}')
    for field in ("font", "color"):
        if field in selector and (not isinstance(selector[field], int) or isinstance(selector[field], bool)):
            fail(where, f'"{field}" is a number')
    if "alpha" in selector and (not is_count(selector["alpha"]) or selector["alpha"] > OPAQUE_ALPHA):
        fail(where, f'"alpha" is a line\'s alpha, 0 to {OPAQUE_ALPHA}')
    if "trans" in selector and not is_count(selector["trans"]):
        fail(where, '"trans" is a box\'s mode, as D2GFX_DrawRectangle takes it')
    for field in ("rect", "inside"):
        if field in selector and not is_rect(selector[field]):
            fail(where, f'"{field}" is [x, y, width, height]')
    if "tolerance" in selector:
        if not is_count(selector["tolerance"]):
            fail(where, '"tolerance" is a number of pixels, 0 or more')
        if not any(relation in selector for relation in RELATIONS):
            fail(where, '"tolerance" is how closely a relation holds, and there is none beside it')
    for relation in RELATIONS:
        if relation in selector:
            if isinstance(selector[relation], list) and not selector[relation]:
                fail(where, f'"{relation}" is a selector, or a list of them that all hold')
            for target in targets(selector, relation):
                validate_selector(where, target, f'"{relation}"', related=True)


def targets(selector, relation):
    """What a relation is measured against: one selector, or a list of them
    that each hold."""
    value = selector[relation]
    return value if isinstance(value, list) else [value]


def refs_in(selector):
    """The names of the kept items a selector is measured against."""
    if "ref" in selector:
        return [selector["ref"]]
    return [name for relation in RELATIONS if relation in selector
            for target in targets(selector, relation) for name in refs_in(target)]


def validate_target(where, action):
    """An action of a do step aimed at something drawn, as {"click": SELECTOR}."""
    kinds = [kind for kind in TARGET_ACTIONS if kind in action]
    if len(kinds) != 1:
        fail(where, f'an action aimed at something drawn names one of {", ".join(TARGET_ACTIONS)}')
    kind = kinds[0]
    extra = set(action) - {kind, "timeout"} - TARGET_ACTIONS[kind]
    if extra:
        fail(where, f'a {kind} does not take {", ".join(sorted(extra))}')
    if isinstance(action[kind], dict) and "object" in action[kind]:
        if kind not in OBJECT_ACTIONS:
            fail(where, f'an action aimed at an object is one of {", ".join(OBJECT_ACTIONS)}')
        if set(action[kind]) != {"object"} or not isinstance(action[kind]["object"], str):
            fail(where, '{"object": NAME} names an object as the state lists it, and has nothing else')
    else:
        validate_selector(where, action[kind], f'"{kind}"')
    if "timeout" in action and (not isinstance(action["timeout"], (int, float)) or action["timeout"] <= 0):
        fail(where, '"timeout" is a number of seconds')
    if kind == "drag":
        by = action.get("by")
        if not (isinstance(by, list) and len(by) == 2
                and all(isinstance(v, int) and not isinstance(v, bool) for v in by)):
            fail(where, 'a drag is "by" [dx, dy] from where it starts')
    if kind == "wheel":
        notches = action.get("notches")
        if not (isinstance(notches, int) and not isinstance(notches, bool) and notches != 0):
            fail(where, 'a wheel turns "notches": N, up for more than 0 and down for less')


def validate_actions(where, key, actions):
    if not isinstance(actions, list) or not actions or not all(isinstance(a, (str, dict)) for a in actions):
        fail(where, f'"{key}" is a list of input actions')
    for action in actions:
        if isinstance(action, dict):
            validate_target(where, action)
            continue
        try:
            bhctl.validate_action(action)
        except HarnessError as error:
            fail(where, str(error).splitlines()[0])


def is_count(value):
    return isinstance(value, int) and not isinstance(value, bool) and value >= 0


def validate_item_matcher(where, matcher):
    if not isinstance(matcher, dict) or not matcher:
        fail(where, '"item" is an object of fields to match')
    for field in matcher:
        if field not in ITEM_FIELDS:
            fail(where, f'"item" has no field {field!r}; it takes {", ".join(sorted(ITEM_FIELDS))}')
    for field in ("code", "name", "contains"):
        if field in matcher and not isinstance(matcher[field], str):
            fail(where, f'"{field}" is a string')
    if "id" in matcher and not is_count(matcher["id"]):
        fail(where, '"id" is a unit id')


def validate_drop(where, step):
    source = step["drop"]
    if not isinstance(source, dict):
        fail(where, '"drop" is an object: {"capture": FILE, "code": CODE} or {"packet": HEX}')
    extra = set(source) - DROP_FIELDS
    if extra:
        fail(where, f'"drop" does not take {", ".join(sorted(extra))}')
    if ("packet" in source) == ("capture" in source):
        fail(where, '"drop" takes a "capture" to pick from or a "packet", one of them')
    if "packet" in source:
        if set(source) != {"packet"}:
            fail(where, '"code", "name" and "nth" pick from a "capture"')
        if not isinstance(source["packet"], str) or not re.fullmatch(r"(?:[0-9a-fA-F]{2})+", source["packet"]):
            fail(where, '"packet" is the item packet as hex')
    else:
        if not isinstance(source["capture"], str) or not source["capture"]:
            fail(where, '"capture" is the path of an item capture')
        for field in ("code", "name"):
            if field in source and not isinstance(source[field], str):
                fail(where, f'"{field}" is a string')
        if "nth" in source and not is_count(source["nth"]):
            fail(where, '"nth" is which of the matching drops, from 0')
    offset = step.get("offset", [0, 0])
    if not (isinstance(offset, list) and len(offset) == 2
            and all(isinstance(v, int) and not isinstance(v, bool) for v in offset)):
        fail(where, '"offset" is [dx, dy] from the character, in map tiles')


def validate_step(index, step):
    where = f"step {index}"
    if not isinstance(step, dict):
        fail(where, "a step is an object")
    kinds = [kind for kind in STEP_KINDS if kind in step]
    if len(kinds) != 1:
        fail(where, f"a step names exactly one of {', '.join(STEP_KINDS)}")
    kind = kinds[0]
    extra = set(step) - STEP_KINDS[kind]
    if extra:
        fail(where, f"a {kind} step does not take {', '.join(sorted(extra))}")
    if "timeout" in step and (not isinstance(step["timeout"], (int, float)) or step["timeout"] <= 0):
        fail(where, '"timeout" is a number of seconds')

    if kind == "do":
        validate_actions(where, "do", step["do"])
    elif kind == "wait":
        screens = step["wait"] if isinstance(step["wait"], list) else [step["wait"]]
        if not screens or not all(isinstance(s, str) and s for s in screens):
            fail(where, '"wait" is a screen, or a list of them')
    elif kind == "check":
        if not isinstance(step["check"], str) or not step["check"].strip():
            fail(where, '"check" says what should be true')
        if not any(part in step for part in ("state", "drawn", "item", "baseline")):
            fail(where, 'a check has "state", and "drawn", "item" or "baseline"')
        if sum(part in step for part in ("drawn", "item", "baseline")) > 1:
            fail(where, 'a check has "drawn", "item" or "baseline", one of them')
        if "baseline" in step:
            if not isinstance(step["baseline"], str) or not re.fullmatch(r"[A-Za-z0-9_-]+", step["baseline"]):
                fail(where, '"baseline" is a name of letters, digits, - and _, for the file')
            if not is_rect(step.get("inside")):
                fail(where, 'a "baseline" is of what is drawn "inside": [x, y, width, height]')
        elif "inside" in step:
            fail(where, '"inside" says what a "baseline" is of')
        if "renderer" in step and step["renderer"] not in bhctl.RENDERERS:
            fail(where, f'"renderer" is one of {", ".join(bhctl.RENDERERS)}, the one the check is for')
        if "state" in step and (not isinstance(step["state"], dict) or not step["state"]):
            fail(where, '"state" is an object of paths to the values expected there')
        if "drawn" in step:
            validate_selector(where, step["drawn"])
        if "as" in step:
            if "drawn" not in step:
                fail(where, '"as" keeps the item "drawn" matched')
            if not isinstance(step["as"], str) or not NAME.fullmatch(step["as"]):
                fail(where, '"as" is a name of letters, digits, - and _')
            if step.get("count", 1) != 1:
                fail(where, '"as" keeps one item, so the check is of exactly one')
        if "item" in step:
            validate_item_matcher(where, step["item"])
        if "count" in step:
            if "drawn" not in step and "item" not in step:
                fail(where, '"count" counts what "drawn" or "item" matches')
            if not is_count(step["count"]):
                fail(where, '"count" is a whole number')
    elif kind == "drop":
        validate_drop(where, step)
    elif kind == "session":
        if not isinstance(step["session"], str) or not step["session"]:
            fail(where, '"session" is the path of a session log')
    elif kind in ("shot", "record", "drawlog"):
        if not isinstance(step[kind], str) or not re.fullmatch(r"[A-Za-z0-9_-]+", step[kind]):
            fail(where, f'"{kind}" is a name of letters, digits, - and _, for the file')
        if "crop" in step and not is_rect(step["crop"]):
            fail(where, '"crop" is [x, y, width, height]')
        if "seconds" in step and (isinstance(step["seconds"], bool) or not isinstance(step["seconds"], (int, float))
                                  or not 0 < step["seconds"] <= RECORD_MAX_SECONDS):
            fail(where, f'"seconds" is how long to record for, more than 0 and at most {RECORD_MAX_SECONDS}')
    elif step[kind] is not True:
        fail(where, f'"{kind}" is true')

    if "hold" in step:
        if not isinstance(step["hold"], list) or not all(isinstance(k, str) for k in step["hold"]):
            fail(where, '"hold" is a list of keys')
        for key in step["hold"]:
            try:
                bhctl.virtual_key(key)
            except HarnessError as error:
                fail(where, str(error))
    if "during" in step:
        validate_actions(where, "during", step["during"])


def step_selectors(step):
    """Every selector a step judges or aims at."""
    aimed = [next(action[kind] for kind in TARGET_ACTIONS if kind in action)
             for action in step.get("do", []) + step.get("during", []) if isinstance(action, dict)]
    return aimed + ([step["drawn"]] if "drawn" in step else [])


def validate_refs(steps):
    """Refuses a ref to an item no earlier step keeps, and a name kept twice,
    among the steps a run takes: those of the renderer it is drawn with."""
    kept = set()
    for index, step in steps:
        for selector in step_selectors(step):
            for name in refs_in(selector):
                if name not in kept:
                    fail(f"step {index}", f'no step before this one keeps an item "as" {name!r}')
        if "as" in step:
            if step["as"] in kept:
                fail(f"step {index}", f'an item is kept "as" {step["as"]!r} already')
            kept.add(step["as"])


def load_scenario(data):
    """The scenario, checked whole before anything runs, so a mistake in step
    nine costs nothing to find."""
    if not isinstance(data, dict):
        fail("top", "a scenario is an object")
    extra = set(data) - TOP_FIELDS
    if extra:
        fail("top", f"unknown fields {', '.join(sorted(extra))}")
    if not isinstance(data.get("title"), str) or not data["title"].strip():
        fail("top", '"title" says what the scenario shows')
    start = data.get("start", "game")
    if start not in STARTS:
        fail("top", f'"start" is one of {", ".join(STARTS)}')
    name = data.get("name", "Agent")
    if not isinstance(name, str) or not name.isalpha() or not 2 <= len(name) <= 15:
        fail("top", '"name" is a character name: 2 to 15 letters')
    character = data.get("character")
    if character is not None:
        if not isinstance(character, str) or not character:
            fail("top", '"character" is the path of a character save (.d2s)')
        if "name" in data:
            fail("top", '"name" names a new character, and a scenario with a "character" plays that one')
    difficulty = data.get("difficulty", "normal")
    if difficulty not in bhctl.DIFFICULTIES:
        fail("top", f'"difficulty" is one of {", ".join(bhctl.DIFFICULTIES)}')
    if difficulty != "normal" and character is None:
        fail("top", 'a new character plays Normal: another "difficulty" needs a "character" that has reached it')
    settings = data.get("settings", {})
    if not isinstance(settings, dict) or not all(
            isinstance(k, str) and isinstance(v, str) and k and "\n" not in k + v for k, v in settings.items()):
        fail("top", '"settings" maps BH_settings.cfg keys to the values to write, both strings')
    renderer = data.get("renderer", bhctl.DEFAULT_RENDERER)
    if renderer not in bhctl.RENDERERS:
        fail("top", f'"renderer" is one of {", ".join(bhctl.RENDERERS)}')
    window = data.get("window")
    if window is not None and not (isinstance(window, list) and len(window) == 2 and all(is_count(v) for v in window)):
        fail("top", '"window" is [width, height], the window D2GL scales the game into')
    d2gl = data.get("d2gl", {})
    if not isinstance(d2gl, dict) or not all(isinstance(k, str) and isinstance(v, str) for k, v in d2gl.items()):
        fail("top", '"d2gl" maps d2gl.ini settings, as "Section.key", to the values to write, both strings')
    if renderer != "d2gl" and (window is not None or d2gl):
        fail("top", '"window" and "d2gl" are for a scenario drawn by D2GL, not GDI')
    if renderer == "d2gl":
        try:
            bhctl.d2gl_ini(window or bhctl.default_window(), d2gl)
        except HarnessError as error:
            fail("top", str(error))
    steps = data.get("steps")
    if not isinstance(steps, list) or not steps:
        fail("top", '"steps" is a list of steps')
    for index, step in enumerate(steps, 1):
        validate_step(index, step)
    baselines = [step["baseline"] for step in steps if "baseline" in step]
    if len(set(baselines)) != len(baselines):
        fail("top", "two baselines have the same name, and so the same file")
    # A check for another renderer is left out, as if it were not written.
    kept = [(index, step) for index, step in enumerate(steps, 1) if step.get("renderer", renderer) == renderer]
    steps = [step for _, step in kept]
    if renderer == "d2gl" and any("baseline" in step for step in steps):
        fail("top", 'a "baseline" is of what the GDI renderer draws: the scenario needs "renderer": "gdi"')
    validate_refs(kept)
    return {"title": data["title"], "start": start, "name": name, "character": character,
            "difficulty": difficulty, "settings": settings, "renderer": renderer, "window": window,
            "d2gl": d2gl, "steps": steps}


# --- checks -------------------------------------------------------------------

COLOR_CODE = re.compile("ÿc.")


def plain_text(text):
    """Drawn text without the game's colour codes, as a player reads it."""
    return COLOR_CODE.sub("", text)


MISSING = object()


def lookup(state, path):
    value = state
    for part in path.split("."):
        if isinstance(value, dict) and part in value:
            value = value[part]
        elif isinstance(value, list) and part.isdigit() and int(part) < len(value):
            value = value[int(part)]
        else:
            return MISSING
    return value


def check_state(expected, state):
    """Whether every path holds its expected value, and what each held."""
    seen = {path: lookup(state, path) for path in expected}
    ok = all(seen[path] is not MISSING and seen[path] == value for path, value in expected.items())
    return ok, {path: (None if value is MISSING else value) for path, value in seen.items()}


def bounds(item):
    if "rect" in item:
        return item["rect"]
    (x1, y1), (x2, y2) = item["from"], item["to"]
    return [min(x1, x2), min(y1, y2), abs(x2 - x1), abs(y2 - y1)]


def inside(rect, area):
    x, y, w, h = rect
    ax, ay, aw, ah = area
    return ax <= x and ay <= y and x + w <= ax + aw and y + h <= ay + ah


def matches(matcher, item):
    """Whether the item has every field the matcher gives, its relations
    aside: those are of the item to others, which select() judges."""
    if "kind" in matcher and item["kind"] != matcher["kind"]:
        return False
    text = plain_text(item.get("text", ""))
    if "text" in matcher and (item["kind"] != "text" or text != matcher["text"]):
        return False
    if "contains" in matcher and (item["kind"] != "text" or matcher["contains"] not in text):
        return False
    for field in ("icon", "image", "window"):
        if field in matcher and (item["kind"] != field or item.get(field) != matcher[field]):
            return False
    for field in ("font", "color"):
        if field in matcher and item.get(field) != matcher[field]:
            return False
    if "alpha" in matcher and (item["kind"] != "line" or item.get("alpha", OPAQUE_ALPHA) != matcher["alpha"]):
        return False
    if "trans" in matcher and (item["kind"] != "box" or item.get("trans") != matcher["trans"]):
        return False
    if "rect" in matcher and bounds(item) != matcher["rect"]:
        return False
    if "inside" in matcher and not inside(bounds(item), matcher["inside"]):
        return False
    return True


def spans_meet(start, size, other_start, other_size, tolerance):
    """Whether two spans along one axis share a pixel, or come within the
    tolerance of it. A span with no size is a pixel wide, as a line along the
    other axis is drawn."""
    return (start < other_start + max(other_size, 1) + tolerance
            and other_start < start + max(size, 1) + tolerance)


def relate(relation, item, other, tolerance):
    """Whether the item stands to the other as the relation says, to within
    the tolerance in pixels."""
    x, y, w, h = bounds(item)
    ox, oy, ow, oh = bounds(other)
    if relation == "left_of":
        return x + w <= ox + tolerance
    if relation == "right_of":
        return x >= ox + ow - tolerance
    if relation == "above":
        return y + h <= oy + tolerance
    if relation == "below":
        return y >= oy + oh - tolerance
    if relation == "row_of":
        return spans_meet(y, h, oy, oh, tolerance)
    if relation == "column_of":
        return spans_meet(x, w, ox, ow, tolerance)
    if relation == "within":
        return inside([x, y, w, h], [ox - tolerance, oy - tolerance, ow + 2 * tolerance, oh + 2 * tolerance])
    if relation == "same_left":
        return abs(x - ox) <= tolerance
    if relation == "same_right":
        return abs((x + w) - (ox + ow)) <= tolerance
    if relation == "same_top":
        return abs(y - oy) <= tolerance
    if relation == "same_bottom":
        return abs((y + h) - (oy + oh)) <= tolerance
    if relation == "set_in_from":
        return x > ox + tolerance
    if relation == "same_text":
        return item["kind"] == other["kind"] == "text" and plain_text(item["text"]) == plain_text(other["text"])
    raise ValueError(relation)


def select(selector, items, kept):
    """The items drawn that the selector matches, in the order drawn: those
    with its fields that stand as each of its relations says to at least one
    item that relation's own selector matches. kept maps the names checks
    kept items "as" to those items."""
    if "ref" in selector:
        return [kept[selector["ref"]]]
    found = [item for item in items if matches(selector, item)]
    tolerance = selector.get("tolerance", 0)
    for relation in RELATIONS:
        if relation in selector:
            for target in targets(selector, relation):
                others = select(target, items, kept)
                found = [item for item in found
                         if any(other is not item and relate(relation, item, other, tolerance) for other in others)]
    return found


def related_items(selector, items, kept):
    """What the selector's relations are measured against, at most a few of
    each, for the evidence: the other end of every relation."""
    shown = []
    for relation in RELATIONS:
        if relation in selector:
            for target in targets(selector, relation):
                for other in select(target, items, kept)[:NEAR_MISSES]:
                    if all(other is not seen for seen in shown):
                        shown.append(other)
    return shown[:RELATED_SHOWN]


def near_misses(matcher, items):
    """What reads like what was asked for, for a check that found none:
    usually the right thing, a pixel or a colour away. For a selector with
    relations, the items with its fields whose relations did not hold."""
    if any(relation in matcher for relation in RELATIONS):
        own = [item for item in items if matches(matcher, item)]
        if own:
            return own[:NEAR_MISSES]
    needle = matcher.get("text", matcher.get("contains"))
    if needle is None:
        return []
    needle = needle.lower()
    return [item for item in items
            if item["kind"] == "text" and needle in plain_text(item["text"]).lower()][:NEAR_MISSES]


def check_drawn(matcher, count, items, kept=None):
    """Whether what BH drew matches: count items exactly, or at least one when
    count is None. Returns (ok, the matching items)."""
    found = select(matcher, items, kept or {})
    ok = len(found) == count if count is not None else bool(found)
    return ok, found


def point_of(item):
    """Where an action aimed at an item lands: the middle of it."""
    x, y, w, h = bounds(item)
    return x + w // 2, y + h // 2


def baseline_items(items, area):
    """What a baseline keeps of a frame: every item BH drew wholly inside the
    area, with what says how it looks and where, in an order that is not the
    order it was drawn in."""
    kept = [{field: item[field] for field in BASELINE_FIELDS if field in item}
            for item in items if inside(bounds(item), area)]
    return sorted(kept, key=lambda item: json.dumps(item, sort_keys=True))


def compare_baseline(saved, now):
    """What a baseline has that is not drawn now, and what is drawn now that
    it has not. An item drawn twice is two items."""
    gone = list(saved)
    new = []
    for item in now:
        if item in gone:
            gone.remove(item)
        else:
            new.append(item)
    return gone, new


def describe_item(item):
    x, y, w, h = bounds(item)
    if item["kind"] == "text":
        return (f'text "{plain_text(item["text"])}" at {x},{y} {w}x{h}, '
                f'font {item.get("font")}, colour {item.get("color")}')
    if item["kind"] == "line":
        (x1, y1), (x2, y2) = item["from"], item["to"]
        alpha = f", alpha {item['alpha']}" if "alpha" in item else ""
        return f"line {x1},{y1} to {x2},{y2}, colour {item.get('color')}{alpha}"
    if item["kind"] == "frame":
        return f"frame around {x},{y} {w}x{h}"
    if item["kind"] == "icon":
        return f'icon "{item.get("icon")}" at {x},{y} {w}x{h}, colour {item.get("color")}'
    if item["kind"] in ("image", "window"):
        return f'{item["kind"]} "{item.get(item["kind"])}" at {x},{y} {w}x{h}'
    return f"box at {x},{y} {w}x{h}, colour {item.get('color')}, trans {item.get('trans')}"


RELATION_WORDS = {
    "left_of": "left of", "right_of": "right of", "above": "above", "below": "below",
    "row_of": "in the row of", "column_of": "in the column of", "within": "within",
    "same_left": "with the same left edge as", "same_right": "with the same right edge as",
    "same_top": "with the same top as", "same_bottom": "with the same bottom as",
    "set_in_from": "set in from", "same_text": "with the same text as",
}


def describe_selector(selector):
    """A selector as words: its fields, then each relation and what it is to."""
    if "ref" in selector:
        return f'the item kept as "{selector["ref"]}"'
    if "object" in selector:
        return f'the object {json.dumps(selector["object"])}'
    parts = []
    for field in ("kind", "text", "contains", "icon", "image", "window", "font", "color", "alpha", "trans", "rect", "inside"):
        if field in selector:
            value = selector[field]
            parts.append(f'{field} {json.dumps(value) if isinstance(value, str) else value}')
    for relation in RELATIONS:
        if relation in selector:
            described = " and ".join(f"({describe_selector(target)})" for target in targets(selector, relation))
            parts.append(f"{RELATION_WORDS[relation]} {described}")
    if selector.get("tolerance"):
        parts.append(f"to within {selector['tolerance']} px")
    return ", ".join(parts)


def describe_matcher(matcher, count):
    if count is None:
        quantity = "at least one item"
    elif count == 0:
        quantity = "no item"
    else:
        quantity = f"exactly {count} item{'s' if count > 1 else ''}"
    return f"{quantity} with {describe_selector(matcher)}"


def target_kind(action):
    return next(kind for kind in TARGET_ACTIONS if kind in action)


def target_input(action, item):
    """The input that carries out an action aimed at an item, as bhctl input
    takes it. A drag presses in the middle of the item and lets go "by" the
    distance asked, moving there in two steps with a pause after each, so that
    what follows the mouse a frame at a time sees it move."""
    kind = target_kind(action)
    x, y = point_of(item)
    if kind == "wheel":
        return [f"wheel:{x},{y},{action['notches']}"]
    if kind != "drag":
        return [f"{kind}:{x},{y}"]
    dx, dy = action["by"]
    return [f"press:{x},{y}", f"move:{x + dx // 2},{y + dy // 2}", "wait:0.3",
            f"move:{x + dx},{y + dy}", "wait:0.3", f"release:{x + dx},{y + dy}"]


def describe_target(action):
    kind = target_kind(action)
    by = f" by {action['by'][0]},{action['by'][1]}" if kind == "drag" else ""
    if kind == "wheel":
        by = f" {action['notches']} notches"
    return f"{kind} ({describe_selector(action[kind])}){by}"


def nearest_object(name, game):
    """The object of that name, as the state lists it, nearest the character,
    or None. A name matches whatever its case."""
    px, py = game["position"]
    named = [each for each in game.get("objects", []) if each["name"].lower() == name.lower()]
    return min(named, key=lambda each: (each["position"][0] - px) ** 2 + (each["position"][1] - py) ** 2,
               default=None)


def same_object(one, other):
    """Whether two of the state's objects are one: their ids alone may not say."""
    return one["id"] == other["id"] and one["txt"] == other["txt"]


def in_view(point, size):
    """Whether a point of the canvas is where the world shows and takes clicks."""
    x, y = point
    width, height = size
    return VIEW_MARGIN <= x <= width - VIEW_MARGIN and VIEW_MARGIN <= y <= height - VIEW_BOTTOM


def within_reach(character, point, size):
    """Whether the character, standing at one point of the canvas, can act on
    what stands at the other."""
    return in_view(point, size) and math.dist(character, point) <= REACH_PIXELS


def walk_point(start, goal, turn, size):
    """Where a click walks from start toward goal, both points of the canvas:
    at most WALK_PIXELS on, turned by turn degrees, and drawn in so that it is in
    view."""
    dx, dy = goal[0] - start[0], goal[1] - start[1]
    distance = math.hypot(dx, dy)
    if distance == 0:
        return list(start)
    angle = math.atan2(dy, dx) + math.radians(turn)
    reach = min(distance, WALK_PIXELS)
    while True:
        point = [round(start[0] + reach * math.cos(angle)), round(start[1] + reach * math.sin(angle))]
        if in_view(point, size) or reach <= 1:
            return point
        reach /= 2


def describe_object(found):
    x, y = found["canvas"]
    return f'object "{found["name"]}" (txt {found["txt"]}, id {found["id"]}) standing at {x},{y}'


def item_matches(matcher, item):
    name = plain_text(item["name"])
    return (matcher.get("code", item["code"]) == item["code"]
            and matcher.get("id", item["id"]) == item["id"]
            and matcher.get("name", name) == name
            and matcher.get("contains", "") in name)


def check_items(matcher, count, items):
    """Whether the items on the ground match, as check_drawn judges what BH
    drew. Returns (ok, the matching items)."""
    found = [item for item in items if item_matches(matcher, item)]
    ok = len(found) == count if count is not None else bool(found)
    return ok, found


def near_item_misses(matcher, items):
    """Items of the code asked for, or named like it, for a check that found
    none: usually the item, named otherwise than expected."""
    needle = matcher.get("name", matcher.get("contains", "")).lower()
    return [item for item in items
            if item["code"] == matcher.get("code")
            or (needle and needle in plain_text(item["name"]).lower())][:NEAR_MISSES]


def describe_ground_item(item):
    x, y = item["position"]
    name = plain_text(item["name"]).replace("\n", " / ")
    return f'{item["code"]} "{name}" at {x},{y}, id {item["id"]}'


def describe_item_matcher(matcher, count):
    parts = [f'{field} {json.dumps(matcher[field]) if isinstance(matcher[field], str) else matcher[field]}'
             for field in ("code", "name", "contains", "id") if field in matcher]
    if count is None:
        quantity = "at least one item on the ground"
    elif count == 0:
        quantity = "no item on the ground"
    else:
        quantity = f"exactly {count} item{'s' if count > 1 else ''} on the ground"
    return f"{quantity} with {', '.join(parts)}"


def mark(bgra, width, height, marks):
    """A copy of the picture with each rectangle outlined in its colour, from
    a list of (rectangle, BGRA). The rectangles are the picture's own pixels."""
    picture = bytearray(bgra)

    def put(x, y):
        if 0 <= x < width and 0 <= y < height:
            offset = (y * width + x) * 4
            picture[offset:offset + 4] = colour

    for (x, y, w, h), colour in marks:
        left, top, right, bottom = x - 1, y - 1, x + max(w, 1), y + max(h, 1)
        if right < 0 or bottom < 0 or left >= width or top >= height:
            continue
        for px in range(max(left, 0), min(right, width - 1) + 1):
            put(px, top)
            put(px, bottom)
        for py in range(max(top, 0), min(bottom, height - 1) + 1):
            put(left, py)
            put(right, py)
    return bytes(picture)


def slug(text, limit=40):
    words = re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")
    return words[:limit].rstrip("-") or "check"


# --- running ------------------------------------------------------------------

def repo_path(text):
    """A path a scenario gives: from the repository's root unless absolute."""
    path = Path(text)
    return path if path.is_absolute() else bhctl.REPO / path


def resolve_drops(scenario):
    """Each drop step's packet, and what it is, by step number: read before the
    game starts, so a capture that is missing or lacks the drop costs nothing."""
    read = {}
    drops = {}
    for index, step in enumerate(scenario["steps"], 1):
        if "drop" not in step:
            continue
        source = step["drop"]
        if "packet" in source:
            drops[index] = (bytes.fromhex(source["packet"]), {"packet": source["packet"]})
            continue
        path = repo_path(source["capture"])
        try:
            if path not in read:
                read[path] = captures.read_drops(path)
            picked = captures.pick(read[path], source.get("code"), source.get("name"), source.get("nth", 0))
        except captures.CaptureError as error:
            fail(f"step {index}", str(error))
        drops[index] = (picked["packet"], {"capture": shown_path(path), "line": picked["line"],
                                           "code": picked["code"], "name": picked["name"]})
    return drops


def check_sessions(scenario):
    """Refuses a session step whose log is not there, before the game starts."""
    for index, step in enumerate(scenario["steps"], 1):
        if "session" in step and not repo_path(step["session"]).is_file():
            fail(f"step {index}", f"no session log at {repo_path(step['session'])}")


class Runner:
    def __init__(self, scenario, out, drops, baselines=None, rebaseline=False):
        self.scenario = scenario
        self.out = out
        self.drops = drops
        self.baselines = baselines
        self.rebaseline = rebaseline
        self.run_id = None
        # The items checks have kept "as" a name, by that name.
        self.kept = {}

    def judge_baseline(self, step, items, last):
        """What a baseline check makes of a frame: (whether it holds, what the
        frame comes to, what to say of it). A run that records waits for two
        frames alike, so that nothing still moving is what gets kept."""
        now = baseline_items(items, step["inside"])
        path = self.baselines / f"{step['baseline']}.json"
        judged = {"file": shown_path(path), "inside": step["inside"], "items": len(now)}
        if self.rebaseline:
            judged["recorded"] = now == last
            return judged["recorded"], now, judged
        if not path.is_file():
            judged["absent"] = True
            return False, now, judged
        saved = json.loads(path.read_text(encoding="utf-8"))
        judged["gone"], judged["new"] = compare_baseline(saved, now)
        return not judged["gone"] and not judged["new"], now, judged

    def file(self, index, name, suffix):
        return f"{index:02d}-{name}{suffix}"

    def evidence_shot(self, index, name, marks=None, crop=None):
        """A screenshot for the report, and a second with each of the marks, a
        list of (rectangle of the canvas, BGRA), outlined where the picture
        shows it."""
        picture = bhctl.grab(self.run_id, crop)
        width, height = picture.width, picture.height
        files = [self.file(index, name, ".png")]
        bhctl.write_png(self.out / files[0], width, height, picture.pixels)
        if marks:
            placed = [(picture.place(rect), colour) for rect, colour in marks]
            files.append(self.file(index, name, ".marked.png"))
            bhctl.write_png(self.out / files[1], width, height, mark(picture.pixels, width, height, placed))
        return files

    def save_json(self, name, data):
        (self.out / name).write_text(json.dumps(data, indent=1, ensure_ascii=False), encoding="utf-8")
        return name

    def check(self, index, step):
        timeout = step.get("timeout", CHECK_TIMEOUT_SECONDS)
        name = slug(step["check"])
        record = {"check": step["check"]}

        def attempt():
            deadline = time.time() + timeout
            kept = None
            while True:
                ok = True
                state = bhctl.state(self.run_id) if "state" in step or "item" in step else None
                if "state" in step:
                    state_ok, seen = check_state(step["state"], state)
                    record["expected"] = step["state"]
                    record["seen"] = seen
                    ok = ok and state_ok
                if "item" in step:
                    items = lookup(state, "game.items")
                    items = [] if items is MISSING else items
                    items_ok, found = check_items(step["item"], step.get("count"), items)
                    record["looked_for"] = describe_item_matcher(step["item"], step.get("count"))
                    record["found_items"] = found
                    record["ground_items"] = len(items)
                    ok = ok and items_ok
                if "drawn" in step:
                    frame = bhctl.drawlog(self.run_id)
                    count = 1 if "as" in step else step.get("count")
                    drawn_ok, found = check_drawn(step["drawn"], count, frame["items"], self.kept)
                    record["looked_for"] = describe_matcher(step["drawn"], count)
                    record["found"] = found
                    record["related"] = related_items(step["drawn"], frame["items"], self.kept)
                    record["drawn_items"] = len(frame["items"])
                    ok = ok and drawn_ok
                if "baseline" in step:
                    frame = bhctl.drawlog(self.run_id)
                    same, kept, record["baseline"] = self.judge_baseline(step, frame["items"], kept)
                    record["drawn_items"] = len(frame["items"])
                    ok = ok and same
                if ok or time.time() >= deadline:
                    break
                time.sleep(CHECK_RETRY_SECONDS)
            if "baseline" in step and record["baseline"].get("recorded"):
                path = self.baselines / f"{step['baseline']}.json"
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(json.dumps(kept, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
            if "item" in step and not ok and not record["found_items"]:
                record["near_items"] = near_item_misses(step["item"], items)
            if "drawn" in step:
                if not ok and not record["found"]:
                    record["near_misses"] = near_misses(step["drawn"], frame["items"])
                if ok and "as" in step:
                    self.kept[step["as"]] = record["found"][0]
                    record["kept_as"] = step["as"]
            if "drawn" in step or "baseline" in step:
                record["drawlog"] = self.save_json(self.file(index, name, ".drawlog.json"), frame)
            if not ok:
                judged = record.get("baseline", {})
                marks = ([(bounds(item), RELATED_BGRA) for item in record.get("related", [])]
                         + [(bounds(item), MATCH_BGRA) for item in record.get("found", []) + judged.get("new", [])]
                         + [(bounds(item), NEAR_BGRA)
                            for item in record.get("near_misses", []) + judged.get("gone", [])])
                record["evidence"] = self.evidence_shot(index, name, marks)
            return ok

        record["outcome"] = "passed" if self.while_held(index, step, record, attempt) else "failed"
        return record

    def while_held(self, index, step, record, then):
        """What then() returns, called with the step's "hold" keys down and its
        "during" input sent, both let go of after."""
        held = [f"down:{key}" for key in step.get("hold", [])]
        return bhctl.send_input(self.run_id, held + self.actions(index, step.get("during", []), record), then=then)

    def step(self, index, step):
        kind = next(kind for kind in STEP_KINDS if kind in step)
        if kind == "check":
            return self.check(index, step)
        record = {"outcome": "done"}
        if kind == "do":
            bhctl.send_input(self.run_id, self.actions(index, step["do"], record))
        elif kind == "wait":
            screens = step["wait"] if isinstance(step["wait"], list) else [step["wait"]]
            record["screen"] = bhctl.wait_screen(self.run_id, screens, step.get("timeout", 60))["screen"]
        elif kind == "shot":
            record["evidence"] = self.while_held(
                index, step, record, lambda: self.evidence_shot(index, step["shot"], crop=step.get("crop")))
        elif kind == "record":
            name = self.file(index, step["record"], "")
            held = [f"down:{key}" for key in step.get("hold", [])]
            taken = bhctl.record(self.run_id, held + self.actions(index, step.get("during", []), record),
                                 step.get("seconds", RECORD_SECONDS), self.out, name)
            reads = [frame.get("read", 0) for frame in taken["frames"]]
            record["recording"] = {"file": f"{name}.json", "frames": len(taken["frames"]),
                                   "dropped": sum(not recording.kept(f) for f in taken["frames"]),
                                   "read": round(sum(reads), 1), "longest_read": round(max(reads, default=0), 1),
                                   "ms": taken["ms"], "events": taken["events"], "spans": taken["spans"]}
        elif kind == "drawlog":
            record["evidence"] = [self.save_json(self.file(index, step["drawlog"], ".json"),
                                                 bhctl.drawlog(self.run_id))]
        elif kind == "drop":
            packet, record["dropped"] = self.drops[index]
            landing = bhctl.drop(self.run_id, packet, step.get("offset", [0, 0]))
            record.update({key: landing[key] for key in ("id", "position", "landed")})
        elif kind == "session":
            record["events"] = bhctl.session(self.run_id, repo_path(step["session"]))["events"]
        elif kind == "leave":
            record["screen"] = bhctl.leave(self.run_id, 60)
        elif kind == "enter":
            record["screen"] = self.enter()["screen"]
        return record

    def actions(self, index, actions, record):
        """What sends a step's actions, those aimed at something drawn among them."""
        return [action if isinstance(action, str) else self.aim(index, action, record) for action in actions]

    def aim(self, index, action, record):
        """What sends an action aimed at something drawn, run when the do step
        reaches it, so that it finds the thing where the input before it left
        it. It looks until its selector matches one item, or its timeout runs
        out, which ends the run: input that lands on the wrong thing would make
        every check after it a guess. It notes in the record what it found and
        where it landed."""
        selector = action[target_kind(action)]
        if "object" in selector:
            return self.approach(index, action, record)

        def resolve():
            deadline = time.time() + action.get("timeout", CHECK_TIMEOUT_SECONDS)
            while True:
                frame = bhctl.drawlog(self.run_id)
                found = select(selector, frame["items"], self.kept)
                if len(found) == 1 or time.time() >= deadline:
                    break
                time.sleep(CHECK_RETRY_SECONDS)
            if len(found) != 1:
                log = self.save_json(self.file(index, "aim", ".drawlog.json"), frame)
                listed = found[:NEAR_MISSES] or near_misses(selector, frame["items"])
                what = "; ".join(describe_item(item) for item in listed)
                if found:
                    raise HarnessError(f"{describe_target(action)} matched {len(found)} items, where it needs one"
                                       f" (draw log {log}): {what}")
                like = f"; what read most like it: {what}" if what else ""
                raise HarnessError(f"{describe_target(action)} matched nothing (draw log {log}){like}")
            sent = target_input(action, found[0])
            record.setdefault("aimed", []).append(
                {"action": describe_target(action), "found": found[0], "at": list(point_of(found[0]))})
            return sent

        return resolve

    def approach(self, index, action, record):
        """What sends an action aimed at an object in the world, run when the do
        step reaches it. It walks toward the nearest object of the name until it
        is within reach, a click at a time, then moves the mouse about where the object
        stands until the game has it under the mouse, and acts there. It turns
        aside from a walk that a unit under the mouse or a wall would stop. Its
        timeout running out ends the run, keeping the state it last read."""
        kind = target_kind(action)
        name = action[kind]["object"]
        deadline = time.time() + action.get("timeout", OBJECT_TIMEOUT_SECONDS)
        turns = {"next": 0}

        def give_up(message, state):
            kept = self.save_json(self.file(index, "aim", ".state.json"), state)
            raise HarnessError(f"{describe_target(action)} {message} (state {kept})")

        def read():
            """The state and the object, or None for the object while the game
            is not up or it is not in a room the client has loaded."""
            state = bhctl.state(self.run_id)
            game = state.get("game")
            return state, nearest_object(name, game) if game else None

        def look():
            state, found = read()
            if found is None:
                if time.time() >= deadline:
                    give_up("found no such object in the rooms the game has loaded", state)
                return [f"wait:{CHECK_RETRY_SECONDS}", look]
            if within_reach(state["game"]["canvas"], found["canvas"], state["size"]):
                return hover(found, list(HOVER_OFFSETS))
            if time.time() >= deadline:
                give_up(f"did not get within reach of the {describe_object(found)}", state)
            return walk(state, found)

        def walk(state, found):
            turn = WALK_TURNS[turns["next"] % len(WALK_TURNS)]
            point = walk_point(state["game"]["canvas"], found["canvas"], turn, state["size"])
            return [f"move:{point[0]},{point[1]}", "wait:0.3", lambda: step_to(point)]

        def step_to(point):
            """Walks to the point unless the mouse is over a unit there, which a
            click would act on instead."""
            state, _ = read()
            if state["game"]["hovered"] is not None:
                turns["next"] += 1
                return [look]
            return [f"click:{point[0]},{point[1]}", lambda: settle(state["game"]["position"])]

        def settle(start):
            """Waits for the character to stop, turning the next walk aside if it
            never moved."""
            last, still = None, 0
            stop = time.time() + WALK_SECONDS
            while time.time() < stop and still < 2:
                time.sleep(CHECK_RETRY_SECONDS / 2)
                position = bhctl.state(self.run_id).get("game", {}).get("position")
                still = still + 1 if position == last else 0
                last = position
            if last == start:
                turns["next"] += 1
            return [look]

        def hover(target, offsets):
            state = bhctl.state(self.run_id)
            found = next((each for each in state.get("game", {}).get("objects", []) if same_object(each, target)),
                         None)
            if found is None or not offsets:
                give_up("never had the object under the mouse", state)
            dx, dy = offsets.pop(0)
            x, y = found["canvas"][0] + dx, found["canvas"][1] + dy
            return [f"move:{x},{y}", lambda: act(found, x, y, offsets)]

        def act(found, x, y, offsets):
            # The game takes up where the mouse is a frame or more after it moves.
            stop = time.time() + HOVER_SECONDS
            while True:
                time.sleep(CHECK_RETRY_SECONDS / 2)
                hovered = bhctl.state(self.run_id).get("game", {}).get("hovered")
                if hovered and hovered["type"] == "object" and same_object(hovered, found):
                    break
                if time.time() >= stop:
                    return hover(found, offsets)
            record.setdefault("aimed", []).append(
                {"action": describe_target(action), "object": found, "at": [x, y]})
            return [] if kind == "move" else [f"{kind}:{x},{y}"]

        return look

    def enter(self):
        return bhctl.enter(self.run_id, self.scenario["name"], 60, self.scenario["difficulty"])

    def run(self, bh_dll, keep):
        """Starts the game, runs every step, and tears the run down unless
        keep. Returns what happened: a record per step run, and the error that
        stopped it, if one did, with a screenshot of the game at that point."""
        records = []
        report = {"records": records}
        current = 0
        try:
            character = self.scenario["character"] and repo_path(self.scenario["character"])
            self.run_id = bhctl.create(bh_dll, self.scenario["settings"], character, self.scenario["renderer"],
                                       self.scenario["window"], self.scenario["d2gl"])
            report["run"] = self.run_id
            bhctl.launch(self.run_id)
            if self.scenario["start"] == "game":
                self.enter()
            for current, step in enumerate(self.scenario["steps"], 1):
                records.append({"index": current, **self.step(current, step)})
        # OSError is a Windows call failing, as posting to a window that has
        # gone does: the run ends as a harness error would.
        except (HarnessError, OSError) as error:
            report["error"] = str(error)
            report["error_step"] = current
            if current:
                records.append({"index": current, "outcome": "error", "error": str(error)})
            if self.run_id:
                try:
                    report["error_evidence"] = self.evidence_shot(current, "at-error")
                except (HarnessError, OSError):
                    pass
        finally:
            if self.run_id and not keep:
                bhctl.teardown(self.run_id)
        return report


# --- reporting ----------------------------------------------------------------

def git(*args):
    try:
        return subprocess.run(["git", *args], cwd=bhctl.REPO, capture_output=True, text=True,
                              check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return None


def shown_path(path):
    """A path as a report shows it: from the repository's root when inside it."""
    try:
        return str(path.resolve().relative_to(bhctl.REPO))
    except ValueError:
        return str(path.resolve())


def build_facts(bh_dll):
    commit = git("rev-parse", "--short", "HEAD")
    return {
        "bh": shown_path(bh_dll),
        "sha256": hashlib.sha256(bh_dll.read_bytes()).hexdigest()[:12],
        "built": time.strftime("%Y-%m-%d %H:%M", time.localtime(bh_dll.stat().st_mtime)),
        "commit": commit,
        "dirty": bool(git("status", "--porcelain", "--untracked-files=no")) if commit else None,
    }


def result_of(report):
    if "error" in report:
        return "error"
    if any(r["outcome"] == "failed" for r in report["records"]):
        return "failed"
    return "passed"


def describe_step(step):
    kind = next(kind for kind in STEP_KINDS if kind in step)
    if kind == "do":
        return "do " + " ".join(md_code(a) if isinstance(a, str) else md_text(describe_target(a))
                                for a in step["do"])
    if kind == "wait":
        screens = step["wait"] if isinstance(step["wait"], list) else [step["wait"]]
        return "wait for " + " or ".join(md_code(s) for s in screens)
    if kind == "check":
        return md_text(step["check"])
    if kind == "drop":
        source = step["drop"]
        if "packet" in source:
            what = "a packet"
        else:
            picked = " ".join(f"{field} {md_code(source[field])}" for field in ("code", "name", "nth") if field in source)
            what = f"from {md_code(source['capture'])}" + (f", {picked}" if picked else "")
        dx, dy = step.get("offset", [0, 0])
        return f"drop {what}, {dx},{dy} from the character"
    if kind == "session":
        return f"show the session log {md_code(step['session'])}"
    if kind in ("shot", "drawlog"):
        return f"{kind} {md_code(step[kind])}"
    if kind == "record":
        sent = " ".join(md_code(a) if isinstance(a, str) else md_text(describe_target(a))
                        for a in step.get("during", []))
        return (f"record {md_code(step['record'])} for {step.get('seconds', RECORD_SECONDS)} s"
                + (f", sending {sent}" if sent else ""))
    return kind


def md_text(text):
    """Text from the game or the scenario, safe inside a Markdown line."""
    return re.sub(r"([\\`*_\[\]<>|])", r"\\\1", text)


def md_code(text):
    """Text shown verbatim, in a code span its own backticks cannot end. A |
    would still end a table cell, so it alone is escaped, as GitHub's tables
    read it even inside code."""
    text = str(text).replace("|", "\\|")
    fence = "``" if "`" in text else "`"
    pad = " " if text.startswith("`") or text.endswith("`") else ""
    return f"{fence}{pad}{text}{pad}{fence}"


def md_evidence(files):
    """Pictures shown, other files linked. A screenshot with its matches marked
    is shown in place of the plain one, which is linked for what the marks
    cover."""
    marked = {name.replace(".marked.png", ".png") for name in files if name.endswith(".marked.png")}
    lines = []
    for name in sorted(files, key=lambda n: not n.endswith(".marked.png")):
        if name in marked:
            lines += ["", f"Unmarked: [{name}]({name})"]
        elif name.endswith(".png"):
            lines += ["", f"![{name}]({name})"]
        else:
            lines += ["", f"[{name}]({name})"]
    return lines


def md_drop(record):
    dropped = record["dropped"]
    if "capture" in dropped:
        name = plain_text(dropped["name"]).replace("\n", " / ")
        what = (f"{md_code(dropped['code'])} \"{md_text(name)}\", recorded at line {dropped['line']}"
                f" of {md_code(dropped['capture'])},")
    else:
        what = "The packet"
    x, y = record["position"]
    if record["landed"]:
        return ["", f"{what} landed at {x},{y} as item {record['id']}."]
    return ["", f"{what} did not land at {x},{y}: BH's item filter stopped it, which is how it hides an item."]


def md_check(record):
    # Only a check that failed has a picture for the outlines to be on.
    pictured = bool(record.get("evidence"))
    lines = []
    if "found_items" in record:
        found = len(record["found_items"])
        lines += ["", f"Looked for {md_text(record['looked_for'])}, among the {record['ground_items']} there."
                  f" Found {found}" + (":" if found else ".")]
        lines += [f"- {md_text(describe_ground_item(item))}" for item in record["found_items"]]
        if record.get("near_items"):
            lines += ["", "What was most like it:"]
            lines += [f"- {md_text(describe_ground_item(item))}" for item in record["near_items"]]
    if "expected" in record:
        lines.append("")
        for path, value in record["expected"].items():
            seen = record["seen"][path]
            verdict = ("as expected" if seen == value
                       else f"expected {md_code(json.dumps(value, ensure_ascii=False))}")
            lines.append(f"- {md_code(path)} is {md_code(json.dumps(seen, ensure_ascii=False))}, {verdict}")
    if "found" in record:
        found = len(record["found"])
        lines += ["", f"Looked for {md_text(record['looked_for'])}, among the {record['drawn_items']} items"
                  f" BH drew ([draw log]({record['drawlog']})). Found {found}"
                  + ((", outlined in magenta:" if pictured else ":") if found else ".")]
        lines += [f"- {md_text(describe_item(item))}" for item in record["found"]]
        if record.get("related"):
            lines += ["", "Measured against" + (", outlined in cyan:" if pictured else ":")]
            lines += [f"- {md_text(describe_item(item))}" for item in record["related"]]
        if record.get("near_misses"):
            lines += ["", "What read most like it, outlined in yellow:"]
            lines += [f"- {md_text(describe_item(item))}" for item in record["near_misses"]]
        if record.get("kept_as"):
            lines += ["", f"Kept as {md_code(record['kept_as'])} for the checks after it."]
    if "baseline" in record:
        judged = record["baseline"]
        x, y, w, h = judged["inside"]
        what = (f"the {judged['items']} items BH drew inside {x},{y} {w}x{h}"
                f" ([draw log]({record['drawlog']}))")
        if judged.get("recorded"):
            lines += ["", f"Recorded {what} as the baseline, {md_code(judged['file'])}."]
        elif "recorded" in judged:
            lines += ["", f"Did not record {what}: no two frames in a row were alike."]
        elif judged.get("absent"):
            lines += ["", f"There is no baseline at {md_code(judged['file'])} to compare {what} with."
                      " A run with `--rebaseline` records one."]
        elif not judged["gone"] and not judged["new"]:
            lines += ["", f"Compared {what} with the baseline, {md_code(judged['file'])}. They are the same."]
        else:
            lines += ["", f"Compared {what} with the baseline, {md_code(judged['file'])}."]
            if judged["new"]:
                lines += ["", "Drawn now and not in the baseline, outlined in magenta:"]
                lines += [f"- {md_text(describe_item(item))}" for item in judged["new"]]
            if judged["gone"]:
                lines += ["", "In the baseline and not drawn now, outlined in yellow where it was:"]
                lines += [f"- {md_text(describe_item(item))}" for item in judged["gone"]]
    return lines


def md_recording(record):
    taken = record["recording"]
    dropped = f", {taken['dropped']} of them kept without their pixels" if taken["dropped"] else ""
    lines = ["", f"[{taken['file']}]({taken['file']}) holds the {taken['frames']} frames the game presented in"
                 f" {taken['ms']:.0f} ms{dropped}. Times are milliseconds from the start of the recording."
                 f" Reading the frames back held the renderer up {taken['read']:.0f} ms in all,"
                 f" {taken['longest_read']:.1f} ms at most for one."]
    if taken["events"]:
        said = [f"{event['input']}{' ' + str(event['key']) if 'key' in event else ''} at {event['ms']:.1f}"
                for event in taken["events"]]
        lines += ["", "The game was given " + ", ".join(said) + "."]
    lines += ["", "| From | To | Lasted | Frames | Longest without a frame | Shows | Frames pictured |",
              "|---|---|---|---|---|---|---|"]
    for span in taken["spans"]:
        if "mean" not in span:
            shows = "no frame kept with its pixels"
        elif span["black"]:
            shows = "black"
        else:
            r, g, b = span["mean"]
            shows = f"mean colour {r:.0f}, {g:.0f}, {b:.0f}, {span['dark']:.1%} black"
        frames = f"{span['frames']}" + (f" ({span['dropped']} without pixels)" if span["dropped"] else "")
        indexes = dict.fromkeys(i for i in (span["first"], span["last"]) if i is not None)
        pictured = " ".join(f"[{index}]({name})" for index, name in zip(indexes, span["pictures"]))
        lines.append(f"| {span['start']:.1f} | {span['end']:.1f} | {span['end'] - span['start']:.1f} | {frames}"
                     f" | {span['longest_wait']:.1f} | {shows} | {pictured} |")
    return lines


def render_markdown(report):
    steps = report["steps"]
    records = {r["index"]: r for r in report["records"]}
    checks = [i for i, step in enumerate(steps, 1) if "check" in step]
    held = sum(records.get(i, {}).get("outcome") == "passed" for i in checks)

    lines = [f"# {md_text(report['title'])}", ""]
    if report["result"] == "error":
        lines.append(f"**Could not finish:** {md_text(report['error'])}")
    elif report["result"] == "failed":
        lines.append(f"**Failed:** {len(checks) - held} of {len(checks)} checks do not hold.")
    else:
        lines.append(f"**Passed:** all {len(checks)} checks hold.")

    build = report["build"]
    lines += ["", "| | |", "|---|---|", f"| Scenario | {md_code(report['scenario'])} |",
              f"| Build | {md_code(build['bh'])}, sha256 {md_code(build['sha256'])}, built {build['built']} |"]
    if build["commit"]:
        changes = ", with uncommitted changes" if build["dirty"] else ""
        lines.append(f"| Checkout | {md_code(build['commit'])}{changes} |")
    if report.get("character"):
        lines.append(f"| Character | {md_code(report['character'])}, in {report['difficulty'].title()} |")
    if report["settings"]:
        listed = "<br>".join(md_code(f"{k}: {v}") for k, v in report["settings"].items())
        lines.append(f"| Settings | {listed} |")
    if report["renderer"] == "d2gl":
        width, height = report["window"]
        listed = "".join("<br>" + md_code(f"{k}={v}") for k, v in report["d2gl"].items())
        version = f" {report['d2gl_version']}" if report.get("d2gl_version") else ""
        lines.append(f"| Renderer | D2GL{version}, in a {width}x{height} window{listed} |")
    else:
        lines.append("| Renderer | GDI |")
    lines.append(f"| Run | {md_code(report.get('run', 'none'))}, started {report['started']},"
                 f" took {report['seconds']} s |")
    if report.get("rebaseline"):
        lines.append("| Baseline | recorded by this run, not compared with |")
    for note in report["notes"]:
        lines.append(f"| Note | {md_text(note)} |")

    if checks:
        lines += ["", "## Checks", "", "| Step | Check | Result |", "|---|---|---|"]
        for index in checks:
            outcome = records[index]["outcome"] if index in records else "not run"
            lines.append(f"| {index} | {md_text(steps[index - 1]['check'])} | {outcome} |")

    lines += ["", "## Steps"]
    if report.get("error") and not report.get("error_step"):
        lines += ["", f"Starting the game failed: {md_text(report['error'])}"]
        lines += md_evidence(report.get("error_evidence", []))
    for index, step in enumerate(steps, 1):
        record = records.get(index)
        lines += ["", f"### {index}. {describe_step(step)} ({record['outcome'] if record else 'not run'})"]
        if not record:
            continue
        if "error" in record:
            lines += ["", md_text(record["error"])]
        if "screen" in record:
            lines += ["", f"At {md_code(record['screen'])}."]
        if "dropped" in record:
            lines += md_drop(record)
        if "events" in record:
            lines += ["", f"The log held {record['events']} events."]
        if record.get("aimed"):
            lines.append("")
            lines += [f"- {md_text(aimed['action'])} found"
                      f" {md_text(describe_object(aimed['object']) if 'object' in aimed else describe_item(aimed['found']))},"
                      f" and went to {aimed['at'][0]},{aimed['at'][1]}" for aimed in record["aimed"]]
        lines += md_check(record)
        if "recording" in record:
            lines += md_recording(record)
        lines += md_evidence(record.get("evidence", []))
        if index == report.get("error_step"):
            lines += md_evidence(report.get("error_evidence", []))
    return "\n".join(lines) + "\n"


def parse_scenario(text):
    """A scenario file's JSON. A key given twice in one object is refused: JSON
    readers keep the last, so a second relation of the same kind would drop the
    first without a word."""
    def unique(pairs):
        keys = [key for key, _ in pairs]
        for key in keys:
            if keys.count(key) > 1:
                raise HarnessError(f'scenario: "{key}" is given twice in one object; a relation that must hold'
                                   " against several things takes a list of selectors")
        return dict(pairs)
    return json.loads(text, object_pairs_hook=unique)


def drawn_by(data, renderer, d2gl):
    """The scenario, drawn by the renderer given and with the D2GL settings
    given, whatever it says itself. None and no settings leave it as it is."""
    if not isinstance(data, dict):
        return data
    data = dict(data)
    if renderer:
        data["renderer"] = renderer
        if renderer != "d2gl":
            data.pop("window", None)
            data.pop("d2gl", None)
    if d2gl and isinstance(data.get("d2gl", {}), dict):
        data["d2gl"] = {**data.get("d2gl", {}), **d2gl}
    return data


def run_scenario(path, out, bh_dll, keep, renderer=None, rebaseline=False, d2gl=None):
    """Runs the scenario at path and writes report.md and report.json into out.
    Returns the report. A renderer and D2GL settings given are what the game is
    drawn with, whatever the scenario says. A run that rebaselines records what
    its baseline checks see, in place of comparing it."""
    try:
        # PowerShell 5.1 writes UTF-8 with a byte order mark.
        data = parse_scenario(Path(path).read_text(encoding="utf-8-sig"))
    except json.JSONDecodeError as error:
        raise HarnessError(f"scenario: {path} is not JSON: {error}") from None
    scenario = load_scenario(drawn_by(data, renderer, d2gl))
    if not bh_dll.exists():
        raise HarnessError(f"no BH.dll at {bh_dll}")
    if scenario["character"]:
        bhctl.character_name(repo_path(scenario["character"]))
    drops = resolve_drops(scenario)
    check_sessions(scenario)
    out = Path(out or REPORTS / f"{time.strftime('%Y%m%d-%H%M%S')}-{Path(path).stem}")
    out.mkdir(parents=True, exist_ok=True)

    shipped = bhctl.shipped_settings_keys()
    started = time.time()
    report = {
        "title": scenario["title"],
        "scenario": shown_path(Path(path)),
        "build": build_facts(bh_dll),
        "character": scenario["character"],
        "difficulty": scenario["difficulty"],
        "settings": scenario["settings"],
        "renderer": scenario["renderer"],
        "window": list(scenario["window"] or bhctl.default_window()) if scenario["renderer"] == "d2gl" else None,
        "d2gl": bhctl.d2gl_settings(scenario["d2gl"]) if scenario["renderer"] == "d2gl" else {},
        "notes": [f'"{key}" is not in the shipped BH_settings.cfg: it was added, and does nothing unless BH reads it'
                  for key in scenario["settings"] if key not in shipped],
        "started": time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(started)),
        "steps": scenario["steps"],
        "rebaseline": rebaseline,
    }
    report.update(Runner(scenario, out, drops, BASELINES / Path(path).stem, rebaseline).run(bh_dll, keep))
    if scenario["renderer"] == "d2gl":
        # Read once the run is made, which brings the base up to date first.
        report["d2gl_version"] = bhctl.d2gl_version()
    report["seconds"] = round(time.time() - started)
    report["result"] = result_of(report)
    (out / "report.json").write_text(json.dumps(report, indent=1, ensure_ascii=False), encoding="utf-8")
    (out / "report.md").write_text(render_markdown(report), encoding="utf-8")
    report["out"] = str(out.resolve())
    return report


# --- several at once ----------------------------------------------------------

def scenario_files(paths):
    """The scenarios named: each file, and every one in each folder."""
    files = []
    for path in map(Path, paths):
        found = sorted(path.glob("*.json")) if path.is_dir() else [path]
        if not found:
            raise HarnessError(f"no scenarios in {path}")
        files += found
    return files


def run_several(files, jobs, options, done):
    """Runs the scenarios, up to jobs of them at a time, each in a bhctl of its
    own with the options given. Calls done with each one's file and what it
    printed as it ends. Returns the worst exit code: 2 for one that could not
    finish, 1 for one with a check that does not hold, 0 when all hold."""
    def run(path):
        ended = subprocess.run([sys.executable, str(Path(bhctl.__file__).resolve()), "scenario", str(path), *options],
                               capture_output=True, text=True, encoding="utf-8", errors="replace")
        done(path, (ended.stdout + ended.stderr).strip())
        # Python exits with 1 when it crashes, and prints no result.
        return 2 if ended.returncode and not ended.stdout.strip() else ended.returncode

    with ThreadPoolExecutor(jobs) as pool:
        return max(pool.map(run, files))
