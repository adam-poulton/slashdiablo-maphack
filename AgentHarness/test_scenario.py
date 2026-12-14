"""The parts of the harness that need no game: reading scenarios, judging
checks, marking evidence, writing reports and overriding settings.

    python -m unittest discover -s AgentHarness
"""

import copy
import re
import shutil
import tempfile
import types
import unittest
from pathlib import Path

import bhctl
import scenario
from bhctl import HarnessError

SETTINGS = (b"// Slash Diablo Default BH_settings\r\n"
            b"Show Settings:          True, VK_NUMPAD8\r\n"
            b"Monster Color[Normal]:   0x5B\r\n"
            b"//Whisper Color[*chat]: 9\r\n"
            b"Reveal Mode: 1\r\n")

SETTINGS_TEXT = {"kind": "text", "rect": [238, 550, 52, 10], "font": 0, "color": 0, "text": "Settings"}
CODEX_TEXT = {"kind": "text", "rect": [238, 569, 38, 10], "font": 0, "color": 0, "text": "Codex"}
CODEX_BOX = {"kind": "box", "rect": [234, 566, 46, 15], "color": 0, "trans": 0}
LEVEL_NAME = {"kind": "text", "rect": [1042, 560, 60, 7], "font": 6, "color": 4, "text": "Den of Evilÿc4"}
PATH_LINE = {"kind": "line", "from": [30, 40], "to": [10, 45], "color": 132}
FRAME = [SETTINGS_TEXT, CODEX_TEXT, CODEX_BOX, LEVEL_NAME, PATH_LINE]

GAME_STATE = {"ok": True, "screen": "game", "size": [1344, 700],
              "game": {"class": "sorceress", "area": 1, "panels": ["inventory"], "position": [5000, 4000]}}


def scenario_with(*steps, **top):
    return {"title": "a scenario", **top, "steps": list(steps)}


class SettingsOverrides(unittest.TestCase):
    def test_a_key_the_file_sets_is_replaced_where_it_is(self):
        out = bhctl.override_settings(SETTINGS, {"Show Settings": "False, VK_F11"})
        self.assertEqual(out.splitlines()[1], b"Show Settings: False, VK_F11")
        self.assertEqual(len(out.splitlines()), len(SETTINGS.splitlines()))

    def test_a_subkeyed_key_is_matched_whole(self):
        out = bhctl.override_settings(SETTINGS, {"Monster Color[Normal]": "0x84"})
        self.assertIn(b"\r\nMonster Color[Normal]: 0x84\r\n", out)

    def test_a_key_the_file_does_not_set_is_added_at_the_end(self):
        out = bhctl.override_settings(SETTINGS, {"Codex Button": "False"})
        self.assertTrue(out.endswith(b"Reveal Mode: 1\r\nCodex Button: False\r\n"))

    def test_a_commented_out_key_is_not_set_but_added(self):
        out = bhctl.override_settings(SETTINGS, {"Whisper Color[*chat]": "4"})
        self.assertIn(b"//Whisper Color[*chat]: 9\r\n", out)
        self.assertTrue(out.endswith(b"Whisper Color[*chat]: 4\r\n"))

    def test_the_rest_of_the_file_is_untouched(self):
        out = bhctl.override_settings(SETTINGS, {"Reveal Mode": "2"})
        self.assertEqual(out.replace(b"Reveal Mode: 2", b"Reveal Mode: 1"), SETTINGS)

    def test_a_file_without_a_final_newline_gets_one_before_an_addition(self):
        out = bhctl.override_settings(b"Reveal Mode: 1", {"Codex Button": "True"})
        self.assertEqual(out, b"Reveal Mode: 1\nCodex Button: True\n")

    def test_keys_are_read_up_to_their_first_colon_after_any_subkey(self):
        self.assertEqual(bhctl.settings_key(b"Item Display[flag:x]: True"), "Item Display[flag:x]")
        self.assertEqual(bhctl.settings_key(b"  Reveal Mode : 1"), "Reveal Mode")
        self.assertIsNone(bhctl.settings_key(b"// Reveal Mode: 1"))
        self.assertIsNone(bhctl.settings_key(b"no colon here"))

    def test_the_shipped_settings_set_the_settings_hotkey(self):
        self.assertIn("Show Settings", bhctl.shipped_settings_keys())


class D2glConfig(unittest.TestCase):
    def sections(self, text):
        sections = {}
        for line in text.splitlines():
            if line.startswith("["):
                section = sections.setdefault(line.strip("[]"), {})
            elif line:
                key, _, value = line.partition("=")
                section[key] = value
        return sections

    def test_the_window_is_a_plain_one_of_the_size_asked_that_holds_nothing_of_the_players(self):
        screen = self.sections(bhctl.d2gl_ini((1612, 840), {}))["Screen"]
        self.assertEqual((screen["window_width"], screen["window_height"]), ("1612", "840"))
        self.assertEqual((screen["fullscreen"], screen["unlock_cursor"], screen["vsync"]), ("false", "true", "false"))

    def test_a_runs_settings_go_in_their_sections(self):
        sections = self.sections(bhctl.d2gl_ini((1344, 700), {"Feature.hd_cursor": "true", "Graphic.fxaa": "true"}))
        self.assertEqual(sections["Feature"]["hd_cursor"], "true")
        self.assertEqual(sections["Graphic"], {"fxaa": "true"})

    def test_hd_text_is_on_as_most_players_have_it_unless_a_run_turns_it_off(self):
        self.assertEqual(self.sections(bhctl.d2gl_ini((1344, 700), {}))["Feature"]["hd_text"], "true")
        off = bhctl.d2gl_ini((1344, 700), {"Feature.hd_text": "false"})
        self.assertEqual((off.count("hd_text="), self.sections(off)["Feature"]["hd_text"]), (1, "false"))

    def test_what_the_sandbox_sets_is_not_a_runs_to_change(self):
        for name in ("Screen.unlock_cursor", "Screen.window_width", "Screen.fullscreen"):
            with self.assertRaises(HarnessError):
                bhctl.d2gl_ini((1344, 700), {name: "true"})

    def test_a_setting_that_could_write_another_line_or_section_is_refused(self):
        for name, value in (("Feature.hd_text", "true\nfullscreen=true"), ("Feature]hd_text", "true"),
                            ("hd_text", "true"), ("Feature.", "true")):
            with self.assertRaises(HarnessError):
                bhctl.d2gl_ini((1344, 700), {name: value})

    def test_the_default_window_is_the_in_game_resolution(self):
        self.assertEqual(bhctl.default_window(), (1344, 700))


class Pictures(unittest.TestCase):
    def test_a_rectangle_is_cut_out_of_a_picture_row_by_row(self):
        width = 4
        pixels = b"".join(bytes([row * 16 + column]) * 4 for row in range(3) for column in range(width))
        self.assertEqual(bhctl.cut(pixels, width, [1, 1, 2, 2]),
                         bytes([0x11] * 4 + [0x12] * 4 + [0x21] * 4 + [0x22] * 4))

    def test_a_canvas_rectangle_is_placed_in_a_crop_of_a_scaled_window(self):
        view = bhctl.Viewport((1344, 700), (800, 600))
        whole = bhctl.Picture(1344, 700, b"", [1344, 700], view, (0, 0))
        self.assertEqual(whole.place([0, 0, 800, 600]), [206, 0, 933, 700])
        x, y, w, h = view.rect_to_window([400, 300, 100, 100])
        crop = bhctl.Picture(w, h, b"", [1344, 700], view, (x, y))
        self.assertEqual(crop.place([400, 300, 100, 100]), [0, 0, w, h])

    def test_a_picture_of_a_loading_game_places_nothing(self):
        with self.assertRaises(HarnessError):
            bhctl.Picture(8, 8, b"", [8, 8], None, (0, 0)).place([0, 0, 1, 1])


class ReadingScenarios(unittest.TestCase):
    def assertRefused(self, data, words):
        with self.assertRaises(HarnessError) as caught:
            scenario.load_scenario(data)
        self.assertIn(words, str(caught.exception))

    def test_a_scenario_starts_in_a_game_as_agent_by_default(self):
        loaded = scenario.load_scenario(scenario_with({"do": ["key:numpad8"]}))
        self.assertEqual(loaded["start"], "game")
        self.assertEqual(loaded["name"], "Agent")
        self.assertEqual(loaded["settings"], {})

    def test_every_kind_of_step_is_read(self):
        scenario.load_scenario(scenario_with(
            {"do": ["click:400,306", "wait:0.5", "text:Agent", "key:esc"]},
            {"wait": ["main_menu", "character_list"], "timeout": 30},
            {"check": "the game is up", "state": {"screen": "game"}},
            {"check": "two buttons", "drawn": {"kind": "box", "inside": [0, 500, 400, 200]}, "count": 2,
             "hold": ["alt"], "timeout": 2},
            {"shot": "after", "crop": [0, 0, 100, 100], "hold": ["alt"], "during": ["move:10,10"]},
            {"record": "act-change", "seconds": 2.5, "hold": ["alt"], "during": ["click:500,187"]},
            {"drawlog": "frame"},
            {"leave": True},
            {"enter": True},
            start="main_menu", name="Tester", settings={"Show Settings": "True, VK_NUMPAD8"}))

    def test_mistakes_are_found_before_anything_runs(self):
        self.assertRefused([], "a scenario is an object")
        self.assertRefused({"steps": [{"leave": True}]}, '"title"')
        self.assertRefused(scenario_with({"leave": True}, start="lobby"), '"start"')
        self.assertRefused(scenario_with({"leave": True}, name="Agent 2"), '"name"')
        self.assertRefused(scenario_with({"leave": True}, settings={"Reveal Mode": 1}), '"settings"')
        self.assertRefused(scenario_with(), '"steps"')
        self.assertRefused(scenario_with({"leave": True}, extra=1), "unknown fields extra")

    def test_a_step_is_refused_with_its_number_and_reason(self):
        self.assertRefused(scenario_with({"leave": True}, {"jump": True}), "step 2: a step names exactly one")
        self.assertRefused(scenario_with({"leave": True, "shot": "x"}), "exactly one")
        self.assertRefused(scenario_with({"do": ["click:1"]}), "expected click:X,Y")
        self.assertRefused(scenario_with({"do": ["key:hyper"]}), "unknown key")
        self.assertRefused(scenario_with({"do": ["fly:1"]}), "unknown action")
        self.assertRefused(scenario_with({"record": "a b"}), '"record" is a name')
        self.assertRefused(scenario_with({"record": "a", "seconds": 0}), '"seconds" is how long to record for')
        self.assertRefused(scenario_with({"record": "a", "seconds": 31}), "at most 30")
        self.assertRefused(scenario_with({"record": "a", "crop": [0, 0, 1, 1]}), "does not take crop")
        self.assertRefused(scenario_with({"wait": "game", "count": 1}), "does not take count")
        self.assertRefused(scenario_with({"check": "x"}), 'a check has "state", and "drawn", "item" or "baseline"')
        self.assertRefused(scenario_with({"check": "x", "baseline": "a", "inside": [0, 0, 9, 9],
                                          "drawn": {"text": "a"}}), "one of them")
        self.assertRefused(scenario_with({"check": "x", "baseline": "a"}), 'drawn "inside"')
        self.assertRefused(scenario_with({"check": "x", "baseline": "../a", "inside": [0, 0, 9, 9]}),
                           "a name of letters")
        self.assertRefused(scenario_with({"check": "x", "state": {"screen": "game"}, "inside": [0, 0, 9, 9]}),
                           '"inside" says')
        self.assertRefused(scenario_with({"check": "x", "drawn": {"txt": "a"}}), "no field 'txt'")
        self.assertRefused(scenario_with({"check": "x", "drawn": {"kind": "circle"}}), '"kind"')
        self.assertRefused(scenario_with({"check": "x", "drawn": {"rect": [1, 2, 3]}}), '"rect"')
        self.assertRefused(scenario_with({"check": "x", "state": {"screen": "game"}, "count": 1}),
                           '"count" counts')
        self.assertRefused(scenario_with({"check": "x", "drawn": {"text": "a"}, "hold": ["hyper"]}),
                           "unknown key")
        self.assertRefused(scenario_with({"shot": "../x"}), "a name of letters")
        self.assertRefused(scenario_with({"shot": "x", "hold": ["hyper"]}), "unknown key")
        self.assertRefused(scenario_with({"leave": "yes"}), '"leave" is true')

    def test_a_baseline_has_a_file_of_its_own_and_is_of_what_gdi_draws(self):
        check = {"check": "as it was", "baseline": "settings", "inside": [0, 0, 460, 400]}
        scenario.load_scenario(scenario_with(check, renderer="gdi"))
        self.assertRefused(scenario_with(check, dict(check), renderer="gdi"), "the same name")
        self.assertRefused(scenario_with(check), "GDI renderer")

    def test_a_check_for_one_renderer_is_left_out_of_a_run_drawn_by_the_other(self):
        gdi = {"check": "a box", "drawn": {"kind": "box"}, "renderer": "gdi"}
        d2gl = {"check": "a line", "drawn": {"kind": "line"}, "renderer": "d2gl"}
        both = {"check": "anything", "drawn": {"color": 125}}
        self.assertEqual(scenario.load_scenario(scenario_with(gdi, d2gl, both))["steps"], [d2gl, both])
        self.assertEqual(scenario.load_scenario(scenario_with(gdi, d2gl, both, renderer="gdi"))["steps"],
                         [gdi, both])
        baseline = {"check": "as it was", "baseline": "settings", "inside": [0, 0, 460, 400], "renderer": "gdi"}
        scenario.load_scenario(scenario_with(baseline, both))
        self.assertRefused(scenario_with(dict(gdi, renderer="opengl")), '"renderer" is one of d2gl, gdi')
        self.assertRefused(scenario_with({"leave": True, "renderer": "gdi"}), "does not take renderer")

    def test_a_scenario_can_play_a_character_in_a_difficulty_it_has_reached(self):
        loaded = scenario.load_scenario(scenario_with({"leave": True}, character="fixtures/Hero.d2s",
                                                      difficulty="hell"))
        self.assertEqual((loaded["character"], loaded["difficulty"]), ("fixtures/Hero.d2s", "hell"))
        self.assertIsNone(scenario.load_scenario(scenario_with({"leave": True}))["character"])

    def test_a_character_is_refused_alongside_a_new_ones_name_or_a_new_one_out_of_normal(self):
        self.assertRefused(scenario_with({"leave": True}, character="Hero.d2s", name="Hero"), '"name" names')
        self.assertRefused(scenario_with({"leave": True}, difficulty="hell"), "a new character plays Normal")
        self.assertRefused(scenario_with({"leave": True}, character="Hero.d2s", difficulty="easy"), '"difficulty"')
        self.assertRefused(scenario_with({"leave": True}, character=""), '"character"')

    def test_a_scenario_is_drawn_by_d2gl_unless_it_asks_for_gdi(self):
        loaded = scenario.load_scenario(scenario_with({"leave": True}, window=[1612, 840],
                                                      d2gl={"Feature.hd_text": "false"}))
        self.assertEqual((loaded["renderer"], loaded["window"], loaded["d2gl"]),
                         ("d2gl", [1612, 840], {"Feature.hd_text": "false"}))
        loaded = scenario.load_scenario(scenario_with({"leave": True}, renderer="gdi"))
        self.assertEqual((loaded["renderer"], loaded["window"], loaded["d2gl"]), ("gdi", None, {}))

    def test_a_run_can_be_drawn_otherwise_than_its_scenario_says(self):
        written = scenario_with({"leave": True}, window=[1612, 840],
                                d2gl={"Feature.hd_text": "true", "Feature.hd_cursor": "true"})
        self.assertEqual(scenario.drawn_by(written, None, {}), written)
        self.assertEqual(scenario.drawn_by(written, None, {"Feature.hd_text": "false"})["d2gl"],
                         {"Feature.hd_text": "false", "Feature.hd_cursor": "true"})
        gdi = scenario.load_scenario(scenario.drawn_by(written, "gdi", {}))
        self.assertEqual((gdi["renderer"], gdi["window"], gdi["d2gl"]), ("gdi", None, {}))
        self.assertRefused(scenario.drawn_by(written, "gdi", {"Feature.hd_text": "false"}), "drawn by D2GL, not GDI")

    def test_what_is_asked_of_d2gl_is_refused_with_its_reason(self):
        self.assertRefused(scenario_with({"leave": True}, renderer="opengl"), '"renderer" is one of d2gl, gdi')
        self.assertRefused(scenario_with({"leave": True}, renderer="gdi", window=[1612, 840]), "drawn by D2GL, not GDI")
        self.assertRefused(scenario_with({"leave": True}, renderer="gdi", d2gl={"Feature.hd_text": "true"}),
                           "drawn by D2GL, not GDI")
        self.assertRefused(scenario_with({"leave": True}, renderer="d2gl", window="1612x840"), '"window" is')
        self.assertRefused(scenario_with({"leave": True}, renderer="d2gl", window=[640, 480]), "at least 800x600")
        self.assertRefused(scenario_with({"leave": True}, renderer="d2gl", d2gl={"hd_text": "true"}), "Section.key")
        self.assertRefused(scenario_with({"leave": True}, renderer="d2gl", d2gl={"Feature.hd_text": True}), '"d2gl" maps')
        self.assertRefused(scenario_with({"leave": True}, renderer="d2gl", d2gl={"Screen.vsync": "true"}),
                           "the sandbox's to set")

    def test_drops_and_item_checks_are_read(self):
        scenario.load_scenario(scenario_with(
            {"drop": {"capture": "BHTests/fixtures/filter-cases.txt", "code": "rin", "nth": 2}, "offset": [2, -1]},
            {"drop": {"packet": "9c0016"}},
            {"check": "the ring lies there", "item": {"code": "rin", "contains": "Ring"}, "count": 1,
             "hold": ["alt"]}))

    def test_a_session_log_to_show_is_read(self):
        loaded = scenario.load_scenario(scenario_with({"session": "BHTests/fixtures/session-baal-runs.jsonl"}))
        scenario.check_sessions(loaded)
        self.assertEqual(scenario.describe_step(loaded["steps"][0]),
                         "show the session log `BHTests/fixtures/session-baal-runs.jsonl`")

    def test_a_session_step_is_refused_with_its_reason(self):
        self.assertRefused(scenario_with({"session": True}), '"session" is the path of a session log')
        self.assertRefused(scenario_with({"session": ""}), '"session" is the path of a session log')
        self.assertRefused(scenario_with({"session": "a.jsonl", "offset": [1, 1]}), "does not take offset")
        with self.assertRaisesRegex(HarnessError, "step 2: no session log at"):
            scenario.check_sessions(scenario.load_scenario(scenario_with(
                {"leave": True}, {"session": "BHTests/fixtures/none.jsonl"})))

    def test_a_drop_or_item_check_is_refused_with_its_reason(self):
        self.assertRefused(scenario_with({"drop": {}}), 'a "capture" to pick from or a "packet"')
        self.assertRefused(scenario_with({"drop": {"capture": "c.txt", "packet": "9c"}}), "one of them")
        self.assertRefused(scenario_with({"drop": {"packet": "9c0", }}), "as hex")
        self.assertRefused(scenario_with({"drop": {"packet": "9c", "code": "rin"}}), "pick from a")
        self.assertRefused(scenario_with({"drop": {"capture": "c.txt", "nth": -1}}), '"nth"')
        self.assertRefused(scenario_with({"drop": {"capture": "c.txt", "quality": "unique"}}), "does not take quality")
        self.assertRefused(scenario_with({"drop": {"capture": "c.txt"}, "offset": [1]}), '"offset"')
        self.assertRefused(scenario_with({"check": "x", "item": {"colour": 3}}), "no field 'colour'")
        self.assertRefused(scenario_with({"check": "x", "item": {"code": "rin"}, "drawn": {"text": "a"}}),
                           '"drawn", "item" or "baseline", one of them')


class StateChecks(unittest.TestCase):
    def test_every_path_must_hold_its_value(self):
        ok, seen = scenario.check_state({"screen": "game", "game.class": "sorceress"}, GAME_STATE)
        self.assertTrue(ok)
        self.assertEqual(seen, {"screen": "game", "game.class": "sorceress"})

    def test_a_value_that_differs_fails_and_says_what_was_there(self):
        ok, seen = scenario.check_state({"game.panels": []}, GAME_STATE)
        self.assertFalse(ok)
        self.assertEqual(seen, {"game.panels": ["inventory"]})

    def test_a_path_into_a_list_takes_an_index(self):
        ok, _ = scenario.check_state({"size.0": 1344, "game.panels.0": "inventory"}, GAME_STATE)
        self.assertTrue(ok)

    def test_a_missing_path_fails_even_against_null(self):
        ok, seen = scenario.check_state({"game.mercenary": None}, GAME_STATE)
        self.assertFalse(ok)
        self.assertEqual(seen, {"game.mercenary": None})


class DrawnChecks(unittest.TestCase):
    def test_text_is_matched_as_a_player_reads_it(self):
        ok, found = scenario.check_drawn({"text": "Den of Evil"}, None, FRAME)
        self.assertTrue(ok)
        self.assertEqual(found, [LEVEL_NAME])

    def test_every_field_given_must_match(self):
        self.assertTrue(scenario.check_drawn({"text": "Codex", "font": 0, "color": 0,
                                              "rect": [238, 569, 38, 10]}, None, FRAME)[0])
        self.assertFalse(scenario.check_drawn({"text": "Codex", "rect": [238, 570, 38, 10]}, None, FRAME)[0])
        self.assertFalse(scenario.check_drawn({"text": "Codex", "color": 4}, None, FRAME)[0])

    def test_contains_finds_part_of_a_text(self):
        ok, found = scenario.check_drawn({"contains": "Sett"}, None, FRAME)
        self.assertEqual(found, [SETTINGS_TEXT])

    def test_inside_takes_what_lies_wholly_within_an_area(self):
        _, found = scenario.check_drawn({"inside": [230, 562, 60, 25]}, None, FRAME)
        self.assertEqual(found, [CODEX_TEXT, CODEX_BOX])
        _, found = scenario.check_drawn({"inside": [235, 562, 60, 25]}, None, FRAME)
        self.assertEqual(found, [CODEX_TEXT])

    def test_a_line_is_matched_by_the_box_around_it(self):
        _, found = scenario.check_drawn({"kind": "line", "rect": [10, 40, 20, 5]}, None, FRAME)
        self.assertEqual(found, [PATH_LINE])

    def test_a_line_logged_without_an_alpha_is_opaque(self):
        faded = dict(PATH_LINE, alpha=102)
        _, found = scenario.check_drawn({"alpha": 255}, None, FRAME + [faded])
        self.assertEqual(found, [PATH_LINE])
        _, found = scenario.check_drawn({"alpha": 102}, None, FRAME + [faded])
        self.assertEqual(found, [faded])

    def test_only_a_box_has_a_mode(self):
        self.assertTrue(scenario.check_drawn({"trans": 0}, None, FRAME)[0])
        self.assertFalse(scenario.check_drawn({"trans": 1}, None, FRAME)[0])
        self.assertFalse(scenario.check_drawn({"kind": "line", "trans": 0}, None, FRAME)[0])
        with self.assertRaisesRegex(HarnessError, '"trans" is'):
            scenario.load_scenario(scenario_with({"check": "x", "drawn": {"trans": -1}}))

    def test_only_a_line_has_an_alpha(self):
        self.assertFalse(scenario.check_drawn({"kind": "box", "alpha": 255}, None, FRAME)[0])

    def test_count_is_exact_and_zero_means_not_drawn(self):
        self.assertTrue(scenario.check_drawn({"font": 0}, 2, FRAME)[0])
        self.assertFalse(scenario.check_drawn({"font": 0}, 1, FRAME)[0])
        self.assertTrue(scenario.check_drawn({"text": "Help"}, 0, FRAME)[0])
        self.assertFalse(scenario.check_drawn({"text": "Codex"}, 0, FRAME)[0])

    def test_a_check_that_found_nothing_shows_what_read_alike(self):
        near = scenario.near_misses({"text": "codex", "color": 4}, FRAME)
        self.assertEqual(near, [CODEX_TEXT])
        self.assertEqual(scenario.near_misses({"kind": "box"}, FRAME), [])

    def test_items_are_described_as_a_person_reads_them(self):
        self.assertEqual(scenario.describe_item(LEVEL_NAME),
                         'text "Den of Evil" at 1042,560 60x7, font 6, colour 4')
        self.assertEqual(scenario.describe_item(PATH_LINE), "line 30,40 to 10,45, colour 132")
        self.assertEqual(scenario.describe_item(dict(PATH_LINE, alpha=102)),
                         "line 30,40 to 10,45, colour 132, alpha 102")
        self.assertEqual(scenario.describe_item({"kind": "frame", "rect": [0, 0, 460, 400]}),
                         "frame around 0,0 460x400")
        self.assertEqual(scenario.describe_matcher({"text": "Codex", "font": 0}, None),
                         'at least one item with text "Codex", font 0')
        self.assertEqual(scenario.describe_matcher({"kind": "box"}, 0), 'no item with kind "box"')
        self.assertEqual(scenario.describe_matcher({"kind": "box"}, 2), 'exactly 2 items with kind "box"')


FORGE = {"kind": "window", "rect": [0, 0, 566, 589], "window": "Forge"}
ICON_LABEL = {"kind": "text", "rect": [217, 254, 26, 10], "font": 0, "color": 15, "text": "Icon"}
ICON_BOX = {"kind": "box", "rect": [303, 244, 112, 27], "color": 0, "trans": 5}
ICON_VALUE = {"kind": "text", "rect": [332, 254, 31, 10], "font": 0, "color": 15, "text": "None"}
CHEVRON = {"kind": "icon", "rect": [400, 254, 9, 9], "color": 208, "icon": "chevron-down"}
SIZE_LABEL = {"kind": "text", "rect": [217, 284, 26, 10], "font": 0, "color": 15, "text": "Size"}
SIZE_VALUE = {"kind": "text", "rect": [333, 284, 31, 10], "font": 0, "color": 15, "text": "None"}
CROSS = {"kind": "icon", "rect": [541, 284, 8, 8], "color": 208, "icon": "close"}
RULE = {"kind": "line", "from": [217, 300], "to": [550, 300], "color": 198}
FORM = [FORGE, ICON_LABEL, ICON_BOX, ICON_VALUE, CHEVRON, SIZE_LABEL, SIZE_VALUE, CROSS, RULE]


def pick(selector, items=FORM, kept=None):
    return scenario.select(selector, items, kept or {})


class Selectors(unittest.TestCase):
    def test_an_icon_and_a_window_are_found_by_their_names(self):
        self.assertEqual(pick({"icon": "close"}), [CROSS])
        self.assertEqual(pick({"window": "Forge"}), [FORGE])
        self.assertEqual(pick({"window": "Codex"}), [])
        self.assertEqual(pick({"kind": "icon"}), [CHEVRON, CROSS])

    def test_text_is_not_an_icons_or_a_windows_name(self):
        self.assertEqual(pick({"text": "Forge"}), [])
        self.assertEqual(pick({"contains": "close"}), [])

    def test_a_row_is_whatever_shares_a_pixel_of_height_with_the_item(self):
        self.assertEqual(pick({"text": "None", "row_of": {"text": "Icon"}}), [ICON_VALUE])
        self.assertEqual(pick({"kind": "box", "row_of": {"text": "Icon"}}), [ICON_BOX])
        self.assertEqual(pick({"kind": "box", "row_of": {"text": "Size"}}), [])

    def test_a_line_with_no_height_has_a_row_a_pixel_tall(self):
        on = {"kind": "box", "rect": [0, 300, 10, 1]}
        under = {"kind": "box", "rect": [0, 301, 10, 1]}
        self.assertEqual(pick({"kind": "line", "row_of": {"kind": "box"}}, [RULE, on]), [RULE])
        self.assertEqual(pick({"kind": "line", "row_of": {"kind": "box"}}, [RULE, under]), [])

    def test_a_side_is_wholly_beyond_the_others_edge(self):
        self.assertEqual(pick({"kind": "text", "right_of": {"text": "Icon"}, "row_of": {"text": "Icon"}}),
                         [ICON_VALUE])
        self.assertEqual(pick({"kind": "text", "left_of": {"text": "Icon"}}), [])
        self.assertEqual(pick({"text": "Size", "below": {"text": "Icon"}}), [SIZE_LABEL])
        self.assertEqual(pick({"text": "Size", "above": {"text": "Icon"}}), [])
        self.assertEqual(pick({"text": "Icon", "above": {"kind": "line"}}), [ICON_LABEL])

    def test_within_is_wholly_inside_the_other(self):
        self.assertEqual(pick({"kind": "text", "within": {"kind": "box"}}), [ICON_VALUE])
        self.assertEqual(len(pick({"kind": "text", "within": {"window": "Forge"}})), 4)

    def test_a_column_is_whatever_shares_a_pixel_of_width(self):
        self.assertEqual(pick({"kind": "text", "column_of": {"icon": "chevron-down"}}), [])
        self.assertEqual(pick({"kind": "icon", "column_of": {"kind": "box"}}), [CHEVRON])

    def test_edges_line_up_exactly_unless_given_a_tolerance(self):
        self.assertEqual(pick({"text": "Size", "same_left": {"text": "Icon"}}), [SIZE_LABEL])
        self.assertEqual(pick({"text": "None", "same_left": {"text": "None"}}), [])
        self.assertEqual(pick({"text": "None", "same_left": {"text": "None"}, "tolerance": 1}),
                         [ICON_VALUE, SIZE_VALUE])
        self.assertEqual(pick({"text": "None", "same_right": {"text": "None"}, "tolerance": 1}),
                         [ICON_VALUE, SIZE_VALUE])
        self.assertEqual(pick({"kind": "text", "same_top": {"kind": "icon", "icon": "close"}}),
                         [SIZE_LABEL, SIZE_VALUE])
        self.assertEqual(pick({"text": "Icon", "same_bottom": {"text": "None"}}), [ICON_LABEL])

    def test_set_in_from_starts_further_right_by_more_than_the_tolerance(self):
        nested = dict(SIZE_LABEL, rect=[229, 284, 26, 10])
        self.assertEqual(pick({"text": "Size", "set_in_from": {"text": "Icon"}}, FORM + [nested]), [nested])
        self.assertEqual(pick({"text": "Size", "set_in_from": {"text": "Icon"}, "tolerance": 12},
                              FORM + [nested]), [])
        self.assertEqual(pick({"text": "Icon", "set_in_from": {"text": "Size"}}, FORM + [nested]), [])

    def test_a_tolerance_lets_a_side_overlap_by_that_much(self):
        touching = {"kind": "box", "rect": [240, 250, 10, 10]}
        self.assertEqual(pick({"kind": "box", "right_of": {"text": "Icon"}}, FORM + [touching]), [ICON_BOX])
        self.assertEqual(pick({"kind": "box", "right_of": {"text": "Icon"}, "tolerance": 3}, FORM + [touching]),
                         [ICON_BOX, touching])

    def test_an_item_is_never_measured_against_itself(self):
        self.assertEqual(pick({"text": "Icon", "same_left": {"text": "Icon"}}), [])
        self.assertEqual(pick({"text": "None", "same_text": {"text": "None"}}), [ICON_VALUE, SIZE_VALUE])

    def test_a_relation_holds_against_any_item_its_selector_matches(self):
        self.assertEqual(pick({"text": "None", "row_of": {"kind": "text", "left_of": {"kind": "box"}}}),
                         [ICON_VALUE, SIZE_VALUE])

    def test_relations_nest_to_name_one_thing_by_another(self):
        beside_size = {"icon": "close", "row_of": {"text": "None", "right_of": {"text": "Size"}}}
        self.assertEqual(pick(beside_size), [CROSS])

    def test_a_relation_given_a_list_holds_against_each_of_them(self):
        self.assertEqual(pick({"text": "None", "row_of": [{"text": "Size"}, {"icon": "close"}]}), [SIZE_VALUE])
        self.assertEqual(pick({"text": "None", "row_of": [{"text": "Icon"}, {"icon": "close"}]}), [])
        self.assertEqual(scenario.describe_selector({"text": "None", "row_of": [{"text": "Size"}, {"icon": "close"}]}),
                         'text "None", in the row of (text "Size") and (icon "close")')
        self.assertEqual(scenario.related_items({"text": "None", "row_of": [{"text": "Size"}, {"icon": "close"}]},
                                                FORM, {}), [SIZE_LABEL, CROSS])

    def test_a_ref_is_the_item_a_check_kept_wherever_it_was(self):
        was = dict(ICON_VALUE, rect=[320, 254, 31, 10])
        self.assertEqual(pick({"text": "None", "right_of": {"ref": "before"}}, kept={"before": was}), [])
        self.assertEqual(pick({"text": "None", "right_of": {"ref": "before"}, "tolerance": 31},
                              kept={"before": was}), [ICON_VALUE, SIZE_VALUE])
        self.assertEqual(pick({"text": "None", "same_text": {"ref": "before"}, "row_of": {"text": "Icon"}},
                              kept={"before": was}), [ICON_VALUE])

    def test_a_check_judges_by_the_relations_too(self):
        ok, found = scenario.check_drawn({"text": "Size", "same_left": {"text": "Icon"}}, None, FORM)
        self.assertTrue(ok)
        self.assertFalse(scenario.check_drawn({"text": "Size", "same_left": {"text": "None"}}, None, FORM)[0])
        self.assertTrue(scenario.check_drawn({"icon": "close", "row_of": {"text": "Icon"}}, 0, FORM)[0])

    def test_what_a_check_was_measured_against_is_shown_with_it(self):
        related = scenario.related_items({"text": "Size", "same_left": {"text": "Icon"}, "below": {"kind": "box"}},
                                         FORM, {})
        self.assertEqual(related, [ICON_BOX, ICON_LABEL])

    def test_a_relation_that_fails_shows_the_items_that_had_the_fields(self):
        near = scenario.near_misses({"icon": "close", "row_of": {"text": "Icon"}}, FORM)
        self.assertEqual(near, [CROSS])
        self.assertEqual(scenario.near_misses({"text": "Size", "below": {"kind": "line"}}, FORM), [SIZE_LABEL])

    def test_a_selector_is_described_with_its_relations(self):
        self.assertEqual(scenario.describe_selector({"icon": "close", "row_of": {"text": "Icon"}, "tolerance": 2}),
                         'icon "close", in the row of (text "Icon"), to within 2 px')
        self.assertEqual(scenario.describe_selector({"text": "2x", "same_text": {"ref": "zoom"}}),
                         'text "2x", with the same text as (the item kept as "zoom")')
        self.assertEqual(scenario.describe_item(CROSS), 'icon "close" at 541,284 8x8, colour 208')
        self.assertEqual(scenario.describe_item(FORGE), 'window "Forge" at 0,0 566x589')


class ReadingSelectors(unittest.TestCase):
    def assertRefused(self, data, words):
        with self.assertRaises(HarnessError) as caught:
            scenario.load_scenario(data)
        self.assertIn(words, str(caught.exception))

    def check(self, drawn, **extra):
        return {"check": "x", "drawn": drawn, **extra}

    def test_relations_icons_windows_and_kept_items_are_read(self):
        scenario.load_scenario(scenario_with(
            self.check({"text": "Tracker", "same_left": {"text": "Announced"}, "tolerance": 1}, **{"as": "tracker"}),
            self.check({"icon": "plus", "within": {"window": "Forge"}, "row_of": {"ref": "tracker"}}),
            {"do": [{"click": {"text": "Items", "below": {"window": "Forge"}}}, "wait:0.5",
                    {"drag": {"icon": "grip"}, "by": [300, 36], "timeout": 2}]}))

    def test_a_selector_is_refused_with_its_reason(self):
        self.assertRefused(scenario_with(self.check({"text": "a", "beside": {"text": "b"}})), "no field 'beside'")
        self.assertRefused(scenario_with(self.check({"icon": "star"})), '"icon" is one of close')
        self.assertRefused(scenario_with(self.check({"window": 3})), '"window" is a string')
        self.assertRefused(scenario_with(self.check({"text": "a", "tolerance": 2})), "there is none beside it")
        self.assertRefused(scenario_with(self.check({"text": "a", "row_of": {"text": "b"}, "tolerance": -1})),
                           '"tolerance" is a number of pixels')
        self.assertRefused(scenario_with(self.check({"text": "a", "row_of": {}})), '"row_of" is an object')
        self.assertRefused(scenario_with(self.check({"text": "a", "row_of": {"txt": "b"}})), "no field 'txt'")
        self.assertRefused(scenario_with(self.check({"text": "a", "row_of": []})), "a list of them that all hold")
        self.assertRefused(scenario_with(self.check({"text": "a", "row_of": [{"text": "b"}, {"txt": "c"}]})),
                           "no field 'txt'")

    def test_a_key_given_twice_is_refused_rather_than_one_dropped(self):
        with self.assertRaises(HarnessError) as caught:
            scenario.parse_scenario('{"drawn": {"text": "a", "row_of": {"text": "b"}, "row_of": {"text": "c"}}}')
        self.assertIn('"row_of" is given twice', str(caught.exception))
        self.assertEqual(scenario.parse_scenario('{"a": {"b": 1}, "c": [{"b": 2}]}'), {"a": {"b": 1}, "c": [{"b": 2}]})

    def test_a_ref_in_a_list_needs_an_earlier_step_to_keep_its_item(self):
        self.assertRefused(scenario_with(self.check({"text": "a", "row_of": [{"text": "b"}, {"ref": "c"}]})),
                           "keeps an item \"as\" 'c'")

    def test_a_ref_only_names_what_a_relation_is_measured_against(self):
        kept = self.check({"text": "b"}, **{"as": "b"})
        self.assertRefused(scenario_with(kept, self.check({"ref": "b"})), 'cannot be a "ref"')
        self.assertRefused(scenario_with(kept, {"do": [{"click": {"ref": "b"}}]}), 'cannot be a "ref"')
        self.assertRefused(scenario_with(kept, self.check({"text": "a", "row_of": {"ref": "b", "text": "c"}})),
                           "and has nothing else")

    def test_a_ref_needs_an_earlier_step_to_keep_its_item(self):
        uses = self.check({"text": "a", "row_of": {"ref": "b"}})
        self.assertRefused(scenario_with(uses), "step 1: no step before this one keeps an item \"as\" 'b'")
        self.assertRefused(scenario_with(self.check({"text": "b", "row_of": {"ref": "b"}}, **{"as": "b"})),
                           "no step before this one")
        self.assertRefused(scenario_with({"do": [{"click": {"text": "a", "row_of": {"ref": "b"}}}]}),
                           "no step before this one")

    def test_an_item_is_kept_once_under_a_name(self):
        kept = self.check({"text": "b"}, **{"as": "b"})
        self.assertRefused(scenario_with(kept, dict(kept)), "step 2: an item is kept \"as\" 'b' already")

    def test_an_item_kept_for_another_renderer_is_not_there_to_measure_against(self):
        gdi_only = self.check({"text": "b"}, **{"as": "b", "renderer": "gdi"})
        uses = self.check({"text": "a", "row_of": {"ref": "b"}})
        scenario.load_scenario(scenario_with(gdi_only, uses, renderer="gdi"))
        self.assertRefused(scenario_with(gdi_only, uses), "step 2: no step before")

    def test_as_keeps_exactly_one_item_that_drawn_matched(self):
        self.assertRefused(scenario_with({"check": "x", "state": {"screen": "game"}, "as": "s"}), '"as" keeps the item')
        self.assertRefused(scenario_with(self.check({"text": "a"}, **{"as": "a", "count": 2})), "exactly one")
        self.assertRefused(scenario_with(self.check({"text": "a"}, **{"as": "a b"})), '"as" is a name')
        scenario.load_scenario(scenario_with(self.check({"text": "a"}, **{"as": "a", "count": 1})))

    def test_an_aimed_action_is_refused_with_its_reason(self):
        self.assertRefused(scenario_with({"do": [{"tap": {"text": "a"}}]}), "names one of click")
        self.assertRefused(scenario_with({"do": [{"click": {"text": "a"}, "move": {"text": "b"}}]}),
                           "names one of click")
        self.assertRefused(scenario_with({"do": [{"click": {"text": "a"}, "by": [1, 1]}]}), "does not take by")
        self.assertRefused(scenario_with({"do": [{"drag": {"icon": "grip"}}]}), 'a drag is "by" [dx, dy]')
        self.assertRefused(scenario_with({"do": [{"drag": {"icon": "grip"}, "by": [1.5, 0]}]}), 'a drag is "by"')
        self.assertRefused(scenario_with({"do": [{"wheel": {"text": "a"}}]}), 'a wheel turns "notches"')
        self.assertRefused(scenario_with({"do": [{"wheel": {"text": "a"}, "notches": 0}]}), 'a wheel turns')
        self.assertRefused(scenario_with({"do": [{"wheel": {"text": "a"}, "notches": True}]}), 'a wheel turns')
        self.assertRefused(scenario_with({"do": [{"click": {"text": "a"}, "notches": 1}]}), "does not take notches")
        self.assertRefused(scenario_with({"do": [{"click": {}}]}), '"click" is an object')
        self.assertRefused(scenario_with({"do": [{"click": {"text": "a"}, "timeout": 0}]}), '"timeout" is')
        self.assertRefused(scenario_with({"do": [3]}), '"do" is a list of input actions')

    def test_what_a_check_does_while_it_looks_is_refused_as_a_do_is(self):
        self.assertRefused(scenario_with(self.check({"text": "a"}, during=[])), '"during" is a list of input actions')
        self.assertRefused(scenario_with(self.check({"text": "a"}, during=[{"tap": {"text": "a"}}])),
                           "names one of click")
        self.assertRefused(scenario_with(self.check({"text": "a"}, during=[{"press": {"text": "b", "below": {"ref": "c"}}}])),
                           "no step before")
        scenario.load_scenario(scenario_with(self.check({"text": "a"}, during=[{"press": {"text": "a"}}, "move:10,10"])))


class AimedActions(unittest.TestCase):
    def test_an_action_lands_in_the_middle_of_what_it_found(self):
        self.assertEqual(scenario.target_input({"click": {}}, ICON_BOX), ["click:359,257"])
        self.assertEqual(scenario.target_input({"rclick": {}}, CROSS), ["rclick:545,288"])
        self.assertEqual(scenario.point_of(RULE), (383, 300))

    def test_a_drag_presses_on_the_item_and_lets_go_the_distance_away(self):
        grip = {"kind": "icon", "rect": [555, 578, 9, 9], "icon": "grip"}
        self.assertEqual(scenario.target_input({"drag": {}, "by": [300, 36]}, grip),
                         ["press:559,582", "move:709,600", "wait:0.3", "move:859,618", "wait:0.3",
                          "release:859,618"])

    def test_a_wheel_turns_over_the_middle_of_the_item(self):
        self.assertEqual(scenario.target_input({"wheel": {}, "notches": -3}, ICON_BOX), ["wheel:359,257,-3"])
        scenario.load_scenario(scenario_with({"do": [{"wheel": {"text": "a"}, "notches": 2}]}))

    def test_an_aimed_action_is_described_by_what_it_looks_for(self):
        self.assertEqual(scenario.describe_target({"click": {"text": "+ Rule"}}), 'click (text "+ Rule")')
        self.assertEqual(scenario.describe_target({"drag": {"icon": "grip"}, "by": [300, -4]}),
                         'drag (icon "grip") by 300,-4')
        self.assertEqual(scenario.describe_target({"wheel": {"text": "%ILVL%"}, "notches": -3}),
                         'wheel (text "%ILVL%") -3 notches')
        step = {"do": ["key:f9", {"click": {"text": "Items"}}]}
        self.assertEqual(scenario.describe_step(step), 'do `key:f9` click (text "Items")')


class FakeGame:
    """Stands in for bhctl's calls into a run: each draw log asked for is the
    next frame given, the last over and over, and input is sent nowhere."""

    def __init__(self, test, *frames):
        self.frames = list(frames)
        self.sent = []
        for name, stand_in in (("drawlog", self.drawlog), ("send_input", self.send_input)):
            original = getattr(bhctl, name)
            setattr(bhctl, name, stand_in)
            test.addCleanup(setattr, bhctl, name, original)
        test.addCleanup(setattr, scenario, "CHECK_RETRY_SECONDS", scenario.CHECK_RETRY_SECONDS)
        scenario.CHECK_RETRY_SECONDS = 0

    def drawlog(self, run_id):
        frame = self.frames.pop(0) if len(self.frames) > 1 else self.frames[0]
        return {"ok": True, "screen": "game", "items": frame}

    def send_input(self, run_id, actions, then=None):
        pending = list(actions)
        while pending:
            action = pending.pop(0)
            if callable(action):
                pending[0:0] = action()
            else:
                self.sent.append(action)
                self.act(action)
        return then() if then else None

    def act(self, action):
        pass


CENTRE = (672, 326)


class FakeWorld(FakeGame):
    """A game with a waypoint and a stash for an object to be aimed at. The
    character stands in the middle of the canvas and goes at once to where a
    click on open ground lands; the waypoint is under the mouse only 16 pixels
    above where it stands, and its id is the stash's too."""

    def __init__(self, test, waypoint, blocked=()):
        super().__init__(test, [])
        self.position = [5000, 4000]
        self.waypoint = list(waypoint)
        self.mouse = None
        # Canvas points a click walks nowhere from: a wall in the way.
        self.blocked = set(blocked)
        original = bhctl.state
        bhctl.state = self.state
        test.addCleanup(setattr, bhctl, "state", original)
        for name, value in (("HOVER_SECONDS", 0), ("WALK_SECONDS", 0.01)):
            test.addCleanup(setattr, scenario, name, getattr(scenario, name))
            setattr(scenario, name, value)

    def canvas(self, place):
        return [CENTRE[0] + place[0] - self.position[0], CENTRE[1] + place[1] - self.position[1]]

    def objects(self):
        return [{"id": 3, "txt": 267, "name": "bank", "mode": 0, "position": [4990, 4000],
                 "canvas": self.canvas([4990, 4000])},
                {"id": 3, "txt": 119, "name": "Waypoint", "mode": 2, "position": self.waypoint,
                 "canvas": self.canvas(self.waypoint)}]

    def hovered(self):
        for each in self.objects():
            x, y = each["canvas"]
            if each["txt"] == 119 and self.mouse == (x, y - 16):
                return {"type": "object", "id": each["id"], "txt": each["txt"]}
        return None

    def state(self, run_id):
        return {"ok": True, "screen": "game", "size": [1344, 700],
                "game": {"position": list(self.position), "canvas": list(CENTRE), "objects": self.objects(),
                         "hovered": self.hovered()}}

    def act(self, action):
        kind, _, arg = action.partition(":")
        if kind in ("move", "click"):
            self.mouse = tuple(int(v) for v in arg.split(","))
        if kind == "click" and self.hovered() is None and self.mouse not in self.blocked:
            self.position = [self.position[0] + self.mouse[0] - CENTRE[0],
                             self.position[1] + self.mouse[1] - CENTRE[1]]


class RunningAimedActions(unittest.TestCase):
    def runner(self):
        out = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, out)
        runner = scenario.Runner(None, out, {})
        runner.run_id = "run"
        runner.evidence_shot = lambda *args, **kwargs: []
        return runner

    def test_an_action_waits_for_its_target_and_goes_where_it_is_drawn(self):
        game = FakeGame(self, [FORGE], FORM)
        runner = self.runner()
        record = runner.step(1, {"do": ["key:f9", {"click": {"icon": "chevron-down", "row_of": {"text": "Icon"}}},
                                        "wait:0.1"]})
        self.assertEqual(game.sent, ["key:f9", "click:404,258", "wait:0.1"])
        self.assertEqual(record["aimed"], [{"action": 'click (icon "chevron-down", in the row of (text "Icon"))',
                                            "found": CHEVRON, "at": [404, 258]}])

    def test_a_check_looks_once_what_is_done_during_it_is_sent(self):
        game = FakeGame(self, FORM)
        record = self.runner().step(1, {"check": "the value", "drawn": {"text": "None", "row_of": {"text": "Icon"}},
                                        "hold": ["alt"], "during": [{"press": {"text": "Size"}}, "move:10,10"]})
        self.assertEqual(game.sent[0], "down:alt")
        self.assertTrue(game.sent[1].startswith("press:"))
        self.assertEqual(game.sent[2:], ["move:10,10"])
        self.assertEqual((record["outcome"], len(record["aimed"])), ("passed", 1))

    def test_only_a_check_that_fails_is_pictured(self):
        FakeGame(self, FORM)
        runner = self.runner()
        pictured = []
        runner.evidence_shot = lambda index, *args, **kwargs: pictured.append(index) or ["x.png"]
        held = runner.step(1, {"check": "a label", "drawn": {"text": "Size"}})
        self.assertEqual((held["outcome"], "evidence" in held, pictured), ("passed", False, []))
        failed = runner.step(2, {"check": "a label", "drawn": {"text": "Sise"}, "timeout": 0.01})
        self.assertEqual((failed["outcome"], failed["evidence"], pictured), ("failed", ["x.png"], [2]))

    def test_a_shot_is_taken_once_its_keys_are_held_and_its_input_is_sent(self):
        game = FakeGame(self, FORM)
        runner = self.runner()
        runner.evidence_shot = lambda *args, **kwargs: list(game.sent)
        record = runner.step(1, {"shot": "dragging", "hold": ["alt"], "during": ["move:10,10"]})
        self.assertEqual(record["evidence"], ["down:alt", "move:10,10"])

    def test_a_recording_sends_its_input_while_it_records_and_sums_it_up(self):
        game = FakeGame(self, FORM)
        asked = []

        def fake_record(run_id, actions, seconds, out, name):
            asked.append((seconds, name))
            bhctl.send_input(run_id, actions)
            return {"ms": 3000.0, "events": [{"ms": 90.0, "input": "left down"}],
                    "frames": [{"ms": 0.0, "read": 2.5}, {"ms": 40.0, "read": 4.0, "dropped": True}],
                    "spans": ["span"]}

        original = bhctl.record
        bhctl.record = fake_record
        self.addCleanup(setattr, bhctl, "record", original)
        record = self.runner().step(2, {"record": "act-change", "seconds": 2, "hold": ["alt"],
                                        "during": ["click:500,187"]})
        self.assertEqual(game.sent, ["down:alt", "click:500,187"])
        self.assertEqual(asked, [(2, "02-act-change")])
        self.assertEqual(record["recording"], {"file": "02-act-change.json", "frames": 2, "dropped": 1, "read": 6.5,
                                               "longest_read": 4.0, "ms": 3000.0,
                                               "events": [{"ms": 90.0, "input": "left down"}], "spans": ["span"]})

    def test_an_action_that_finds_two_things_stops_the_run_and_names_them(self):
        FakeGame(self, FORM)
        with self.assertRaisesRegex(HarnessError, r'click \(text "None"\) matched 2 items, where it needs one'
                                                  r' \(draw log 01-aim.drawlog.json\): text "None" at 332,254'):
            self.runner().step(1, {"do": [{"click": {"text": "None"}, "timeout": 0.01}]})

    def test_an_action_that_finds_nothing_says_what_read_like_it(self):
        FakeGame(self, FORM)
        with self.assertRaisesRegex(HarnessError, r'matched nothing \(draw log 01-aim.drawlog.json\);'
                                                  r' what read most like it: text "Size" at 217,284'):
            self.runner().step(1, {"do": [{"click": {"text": "size"}, "timeout": 0.01}]})

    def test_a_kept_item_is_what_later_checks_measure_against(self):
        FakeGame(self, FORM)
        runner = self.runner()
        kept = runner.step(1, {"check": "the value", "drawn": {"text": "None", "row_of": {"text": "Icon"}},
                               "as": "value"})
        self.assertEqual((kept["outcome"], kept["kept_as"]), ("passed", "value"))
        self.assertIs(runner.kept["value"], ICON_VALUE)
        later = runner.step(2, {"check": "the next value", "drawn": {"text": "None", "below": {"ref": "value"}}})
        self.assertEqual((later["outcome"], later["found"], later["related"]), ("passed", [SIZE_VALUE], [ICON_VALUE]))

    def test_a_check_that_keeps_an_item_fails_when_it_finds_two(self):
        FakeGame(self, FORM)
        runner = self.runner()
        record = runner.step(1, {"check": "a value", "drawn": {"text": "None"}, "as": "value", "timeout": 0.01})
        self.assertEqual(record["outcome"], "failed")
        self.assertEqual(record["looked_for"], 'exactly 1 item with text "None"')
        self.assertNotIn("value", runner.kept)


class ObjectActions(unittest.TestCase):
    def test_an_action_aimed_at_an_object_names_it_and_nothing_else(self):
        scenario.load_scenario(scenario_with({"do": [{"click": {"object": "Waypoint"}, "timeout": 60}]}))
        scenario.load_scenario(scenario_with({"do": [{"move": {"object": "Waypoint"}}]}))
        self.assertRefused({"drag": {"object": "Waypoint"}, "by": [1, 1]}, "an action aimed at an object is one of")
        self.assertRefused({"click": {"object": "Waypoint", "text": "a"}}, '{"object": NAME} names an object')
        self.assertRefused({"click": {"object": 3}}, '{"object": NAME} names an object')

    def assertRefused(self, action, message):
        with self.assertRaisesRegex(HarnessError, re.escape(message)):
            scenario.load_scenario(scenario_with({"do": [action]}))

    def test_an_action_aimed_at_an_object_is_described_by_its_name(self):
        self.assertEqual(scenario.describe_target({"click": {"object": "Waypoint"}}), 'click (the object "Waypoint")')

    def test_the_nearest_object_of_the_name_is_the_one_aimed_at(self):
        game = {"position": [100, 100], "objects": [
            {"id": 1, "txt": 119, "name": "Waypoint", "position": [140, 100]},
            {"id": 2, "txt": 119, "name": "Waypoint", "position": [90, 95]},
            {"id": 3, "txt": 267, "name": "bank", "position": [100, 101]}]}
        self.assertEqual(scenario.nearest_object("waypoint", game)["id"], 2)
        self.assertIsNone(scenario.nearest_object("Stash", game))

    def test_a_walk_goes_its_length_toward_the_object_and_stays_in_view(self):
        size = [1344, 700]
        self.assertEqual(scenario.walk_point(CENTRE, [1472, 326], 0, size), [872, 326])
        self.assertEqual(scenario.walk_point(CENTRE, [772, 326], 0, size), [772, 326])
        self.assertEqual(scenario.walk_point(CENTRE, [1472, 326], 90, size), [672, 526])
        # Straight down is out of view past the control panel, so the walk is shorter.
        self.assertEqual(scenario.walk_point([672, 500], [672, 2000], 0, size), [672, 550])

    def test_an_object_is_within_reach_when_near_and_in_view(self):
        size = [1344, 700]
        self.assertTrue(scenario.within_reach(CENTRE, [772, 326], size))
        self.assertFalse(scenario.within_reach(CENTRE, [1072, 326], size))
        self.assertFalse(scenario.within_reach([672, 600], [672, 650], size))


class RunningObjectActions(unittest.TestCase):
    def runner(self):
        out = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, out)
        runner = scenario.Runner(None, out, {})
        runner.run_id = "run"
        return runner, out

    def test_a_click_walks_within_reach_and_lands_where_the_object_is_under_the_mouse(self):
        world = FakeWorld(self, waypoint=[5500, 4000])
        runner, _ = self.runner()
        record = runner.step(1, {"do": [{"click": {"object": "Waypoint"}}]})
        self.assertEqual(world.sent, ["move:872,326", "wait:0.3", "click:872,326",
                                      "move:872,326", "wait:0.3", "click:872,326",
                                      "move:772,326", "move:772,310", "click:772,310"])
        self.assertEqual(world.position, [5400, 4000])
        self.assertEqual([(each["object"]["txt"], each["at"]) for each in record["aimed"]], [(119, [772, 310])])

    def test_a_move_finds_the_object_under_the_mouse_and_does_not_click(self):
        world = FakeWorld(self, waypoint=[5100, 4000])
        runner, _ = self.runner()
        runner.step(1, {"do": [{"move": {"object": "Waypoint"}}]})
        self.assertEqual(world.sent, ["move:772,326", "move:772,310"])

    def test_a_walk_that_goes_nowhere_turns_aside(self):
        world = FakeWorld(self, waypoint=[5500, 4000], blocked={(872, 326)})
        runner, _ = self.runner()
        runner.step(1, {"do": [{"click": {"object": "Waypoint"}}]})
        self.assertEqual(world.sent[:6], ["move:872,326", "wait:0.3", "click:872,326",
                                          "move:845,426", "wait:0.3", "click:845,426"])
        self.assertEqual(world.sent[-1][:6], "click:")

    def test_an_object_that_is_not_there_stops_the_run_and_keeps_the_state(self):
        FakeWorld(self, waypoint=[5500, 4000])
        runner, out = self.runner()
        with self.assertRaisesRegex(HarnessError, r'click \(the object "Stash"\) found no such object in the rooms'
                                                  r' the game has loaded \(state 01-aim.state.json\)'):
            runner.step(1, {"do": [{"click": {"object": "Stash"}, "timeout": 0.01}]})
        self.assertTrue((out / "01-aim.state.json").is_file())


class RunningSeveral(unittest.TestCase):
    def test_a_folder_is_every_scenario_in_it(self):
        folder = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, folder)
        with self.assertRaisesRegex(HarnessError, "no scenarios in"):
            scenario.scenario_files([folder])
        for name in ("b.json", "a.json", "notes.md"):
            (folder / name).write_text("{}")
        self.assertEqual([path.name for path in scenario.scenario_files([folder, Path("c.json")])],
                         ["a.json", "b.json", "c.json"])

    def test_the_worst_result_is_the_result_and_each_is_told_of(self):
        ends = {"held": (0, "{}"), "failed": (1, "{}"), "crashed": (1, "")}

        def run(command, **kwargs):
            code, said = ends[command[3]]
            return types.SimpleNamespace(returncode=code, stdout=said, stderr="")

        self.addCleanup(setattr, scenario, "subprocess", scenario.subprocess)
        scenario.subprocess = types.SimpleNamespace(run=run)
        told = []

        def several(*files):
            return scenario.run_several(files, 2, [], lambda path, said: told.append(path))

        self.assertEqual(several("held"), 0)
        self.assertEqual(several("held", "failed"), 1)
        self.assertEqual(several("crashed", "failed"), 2)
        self.assertEqual(sorted(told), ["crashed", "failed", "failed", "held", "held"])


class Baselines(unittest.TestCase):
    AREA = [230, 540, 70, 50]

    def test_a_baseline_keeps_what_is_drawn_inside_its_area_whatever_order_it_came_in(self):
        kept = scenario.baseline_items(FRAME, self.AREA)
        self.assertEqual(len(kept), 3)
        self.assertNotIn(LEVEL_NAME, kept)
        self.assertEqual(kept, scenario.baseline_items(list(reversed(FRAME)), self.AREA))

    def test_a_baseline_keeps_how_an_item_looks_and_nothing_else(self):
        seen = dict(CODEX_BOX, drawn_by="Codex")
        self.assertEqual(scenario.baseline_items([seen], self.AREA), [CODEX_BOX])

    def test_the_same_frame_is_the_same_as_its_baseline(self):
        kept = scenario.baseline_items(FRAME, self.AREA)
        self.assertEqual(scenario.compare_baseline(kept, kept), ([], []))

    def test_what_moved_is_gone_from_where_it_was_and_new_where_it_is(self):
        moved = dict(CODEX_TEXT, rect=[239, 569, 38, 10])
        gone, new = scenario.compare_baseline([SETTINGS_TEXT, CODEX_TEXT], [SETTINGS_TEXT, moved])
        self.assertEqual((gone, new), ([CODEX_TEXT], [moved]))

    def test_an_item_drawn_twice_is_two_items(self):
        gone, new = scenario.compare_baseline([CODEX_BOX], [CODEX_BOX, CODEX_BOX])
        self.assertEqual((gone, new), ([], [CODEX_BOX]))


RING = {"id": 2130706433, "code": "rin", "name": "ÿc5T6 ÿc3Ringÿc3", "position": [4876, 4230]}
SCROLL = {"id": 2130706432, "code": "isc", "name": "ÿc:+ ÿc0ID", "position": [4875, 4230]}
GROUND = [SCROLL, RING]


class ItemChecks(unittest.TestCase):
    def test_an_item_is_named_as_a_player_reads_it(self):
        self.assertTrue(scenario.check_items({"code": "rin", "name": "T6 Ring"}, None, GROUND)[0])
        self.assertFalse(scenario.check_items({"code": "rin", "name": "Ring"}, None, GROUND)[0])

    def test_every_field_given_must_match(self):
        self.assertEqual(scenario.check_items({"contains": "Ring", "id": RING["id"]}, None, GROUND)[1], [RING])
        self.assertFalse(scenario.check_items({"contains": "Ring", "code": "isc"}, None, GROUND)[0])

    def test_count_zero_means_it_is_not_on_the_ground(self):
        self.assertTrue(scenario.check_items({"code": "amu"}, 0, GROUND)[0])
        self.assertFalse(scenario.check_items({"code": "rin"}, 0, GROUND)[0])

    def test_a_check_that_found_nothing_shows_the_items_most_like_it(self):
        self.assertEqual(scenario.near_item_misses({"code": "rin", "name": "T5 Ring"}, GROUND), [RING])
        self.assertEqual(scenario.near_item_misses({"contains": "id"}, GROUND), [SCROLL])

    def test_an_item_is_described_by_its_code_name_and_place(self):
        self.assertEqual(scenario.describe_ground_item(RING), 'rin "T6 Ring" at 4876,4230, id 2130706433')
        self.assertEqual(scenario.describe_item_matcher({"code": "rin"}, 0), 'no item on the ground with code "rin"')


class ResolvingDrops(unittest.TestCase):
    def test_a_drop_is_picked_from_its_capture_before_the_game_starts(self):
        loaded = scenario.load_scenario(scenario_with(
            {"drop": {"capture": "BHTests/fixtures/filter-cases.txt", "code": "rin"}}, {"leave": True},
            {"drop": {"packet": "9c0016"}}))
        drops = scenario.resolve_drops(loaded)
        packet, dropped = drops[1]
        self.assertEqual((packet[0], dropped["code"], dropped["name"]), (0x9C, "rin", "ring"))
        self.assertEqual(dropped["capture"], "BHTests\\fixtures\\filter-cases.txt")
        self.assertEqual(drops[3], (b"\x9c\x00\x16", {"packet": "9c0016"}))

    def test_a_drop_the_capture_lacks_is_refused_with_its_step(self):
        loaded = scenario.load_scenario(scenario_with(
            {"leave": True}, {"drop": {"capture": "BHTests/fixtures/filter-cases.txt", "code": "zzz"}}))
        with self.assertRaisesRegex(HarnessError, "step 2: the capture has 0 drops with code 'zzz'"):
            scenario.resolve_drops(loaded)


class Marking(unittest.TestCase):
    def pixel(self, picture, width, x, y):
        offset = (y * width + x) * 4
        return picture[offset:offset + 4]

    def test_a_rectangle_is_outlined_just_outside_itself(self):
        width, height = 8, 8
        black = bytes(width * height * 4)
        marked = scenario.mark(black, width, height, [([2, 2, 3, 3], scenario.MATCH_BGRA)])
        for x, y in [(1, 1), (5, 1), (1, 5), (5, 5), (3, 1), (1, 3)]:
            self.assertEqual(self.pixel(marked, width, x, y), scenario.MATCH_BGRA, (x, y))
        for x, y in [(2, 2), (4, 4), (3, 3), (6, 6), (0, 0)]:
            self.assertEqual(self.pixel(marked, width, x, y), b"\0\0\0\0", (x, y))

    def test_each_rectangle_takes_its_own_colour(self):
        width, height = 8, 8
        marked = scenario.mark(bytes(width * height * 4), width, height,
                               [([1, 1, 1, 1], scenario.MATCH_BGRA), ([5, 5, 1, 1], scenario.NEAR_BGRA)])
        self.assertEqual(self.pixel(marked, width, 0, 0), scenario.MATCH_BGRA)
        self.assertEqual(self.pixel(marked, width, 4, 4), scenario.NEAR_BGRA)

    def test_an_outline_off_the_edge_is_clipped_and_the_original_kept(self):
        width, height = 4, 4
        black = bytes(width * height * 4)
        marked = scenario.mark(black, width, height, [([0, 0, 10, 10], scenario.MATCH_BGRA),
                                                      ([50, 50, 2, 2], scenario.MATCH_BGRA)])
        self.assertEqual(len(marked), len(black))
        self.assertEqual(black, bytes(width * height * 4))
        self.assertEqual(self.pixel(marked, width, 0, 0), b"\0\0\0\0")


class Reports(unittest.TestCase):
    def report(self, records, **extra):
        steps = [{"do": ["key:numpad8"]},
                 {"check": "the settings window opens", "drawn": {"text": "Settings", "font": 0}},
                 {"check": "no panel is open", "state": {"game.panels": []}},
                 {"shot": "after"}]
        report = {"title": "BH's settings open", "scenario": "smoke.json",
                  "build": {"bh": "AgentRelease\\BH.dll", "sha256": "0123456789ab", "built": "2026-11-26 20:00",
                            "commit": "061d2131", "dirty": True},
                  "settings": {"Show Settings": "True, VK_NUMPAD8"}, "renderer": "gdi", "window": None, "d2gl": {},
                  "notes": [], "started": "2026-11-26 20:01:00",
                  "seconds": 31, "run": "20261126-200100-abcd", "steps": steps, "records": records, **extra}
        report["result"] = scenario.result_of(report)
        return report

    PASSED = [{"index": 1, "outcome": "done"},
              {"index": 2, "outcome": "passed", "check": "the settings window opens",
               "looked_for": 'at least one drawn with text "Settings", font 0', "found": [SETTINGS_TEXT],
               "drawn_items": 5, "drawlog": "02-x.drawlog.json"},
              {"index": 3, "outcome": "passed", "check": "no panel is open", "expected": {"game.panels": []},
               "seen": {"game.panels": []}},
              {"index": 4, "outcome": "done", "evidence": ["04-after.png"]}]

    def test_a_passing_report_says_so_and_what_each_check_found(self):
        text = scenario.render_markdown(self.report(self.PASSED))
        self.assertIn("**Passed:** all 2 checks hold.", text)
        self.assertIn("| 2 | the settings window opens | passed |", text)
        self.assertIn('- text "Settings" at 238,550 52x10, font 0, colour 0', text)
        self.assertNotIn("outlined", text)
        self.assertIn("![04-after.png](04-after.png)", text)
        self.assertIn("- `game.panels` is `[]`, as expected", text)
        self.assertIn("| Checkout | `061d2131`, with uncommitted changes |", text)

    def test_a_failing_check_shows_what_was_there_instead(self):
        records = copy.deepcopy(self.PASSED)
        records[2].update(outcome="failed", seen={"game.panels": ["inventory"]})
        report = self.report(records)
        self.assertEqual(report["result"], "failed")
        text = scenario.render_markdown(report)
        self.assertIn("**Failed:** 1 of 2 checks do not hold.", text)
        self.assertIn('- `game.panels` is `["inventory"]`, expected `[]`', text)

    def test_an_error_names_the_step_and_leaves_the_rest_not_run(self):
        records = copy.deepcopy(self.PASSED[:1])
        records.append({"index": 2, "outcome": "error", "error": "the game exited"})
        report = self.report(records, error="the game exited", error_step=2, error_evidence=["02-at-error.png"])
        self.assertEqual(report["result"], "error")
        text = scenario.render_markdown(report)
        self.assertIn("**Could not finish:** the game exited", text)
        self.assertIn("### 2. the settings window opens (error)", text)
        self.assertIn("![02-at-error.png](02-at-error.png)", text)
        self.assertIn("| 3 | no panel is open | not run |", text)
        self.assertIn("### 4. shot `after` (not run)", text)

    def test_an_action_aimed_at_an_object_says_which_it_found(self):
        records = copy.deepcopy(self.PASSED)
        waypoint = {"id": 3, "txt": 119, "name": "Waypoint", "mode": 2, "position": [5100, 4000],
                    "canvas": [772, 326]}
        records[0]["aimed"] = [{"action": 'click (the object "Waypoint")', "object": waypoint, "at": [772, 310]}]
        text = scenario.render_markdown(self.report(records))
        self.assertIn('- click (the object "Waypoint") found object "Waypoint" (txt 119, id 3) standing at 772,326,'
                      ' and went to 772,310', text)

    def test_a_recording_is_laid_out_as_what_the_screen_showed_and_when(self):
        steps = [{"record": "act-change", "seconds": 3, "during": ["click:500,187"]}]
        spans = [{"start": 0.4, "end": 644.5, "frames": 6, "dropped": 0, "longest_wait": 504.4, "first": 0, "last": 5,
                  "mean": [41.0, 39.0, 33.5], "dark": 0.0801, "black": False,
                  "pictures": ["01-act-change-0000.png", "01-act-change-0005.png"]},
                 {"start": 644.5, "end": 666.8, "frames": 2, "dropped": 1, "longest_wait": 22.3, "first": 6, "last": 6,
                  "mean": [0.0, 0.0, 0.0], "dark": 1.0, "black": True, "pictures": ["01-act-change-0006.png"]},
                 {"start": 666.8, "end": 3008.9, "frames": 1, "dropped": 1, "longest_wait": 2342.1, "first": None,
                  "last": None, "pictures": []}]
        records = [{"index": 1, "outcome": "done",
                    "recording": {"file": "01-act-change.json", "frames": 9, "dropped": 2, "read": 31.4,
                                  "longest_read": 5.25, "ms": 3008.9,
                                  "events": [{"ms": 105.6, "input": "left down"},
                                             {"ms": 110.0, "input": "key down", "key": 13}],
                                  "spans": spans}}]
        text = scenario.render_markdown(self.report(records, steps=steps))
        self.assertIn("### 1. record `act-change` for 3 s, sending `click:500,187` (done)", text)
        self.assertIn("[01-act-change.json](01-act-change.json) holds the 9 frames the game presented in 3009 ms,"
                      " 2 of them kept without their pixels. Times are milliseconds from the start of the recording."
                      " Reading the frames back held the renderer up 31 ms in all, 5.2 ms at most for one.", text)
        self.assertIn("The game was given left down at 105.6, key down 13 at 110.0.", text)
        self.assertIn("| 0.4 | 644.5 | 644.1 | 6 | 504.4 | mean colour 41, 39, 34, 8.0% black"
                      " | [0](01-act-change-0000.png) [5](01-act-change-0005.png) |", text)
        self.assertIn("| 644.5 | 666.8 | 22.3 | 2 (1 without pixels) | 22.3 | black | [6](01-act-change-0006.png) |",
                      text)
        self.assertIn("| no frame kept with its pixels |  |", text)

    def test_a_failure_to_start_is_reported_before_the_steps(self):
        report = self.report([], error="launch failed (3)", error_step=0)
        text = scenario.render_markdown(report)
        self.assertIn("Starting the game failed: launch failed (3)", text)
        self.assertIn("### 1. do `key:numpad8` (not run)", text)

    def test_text_from_the_game_cannot_break_the_markdown(self):
        self.assertEqual(scenario.md_text("a|b *c* <d>"), r"a\|b \*c\* \<d\>")

    def test_code_is_shown_verbatim_but_for_a_table_cell_ending_bar(self):
        self.assertEqual(scenario.md_code("Show Settings: True, VK_F10"), "`Show Settings: True, VK_F10`")
        self.assertEqual(scenario.md_code("a|b"), r"`a\|b`")
        self.assertEqual(scenario.md_code("`x`"), "`` `x` ``")

    def test_settings_are_listed_verbatim(self):
        text = scenario.render_markdown(self.report(self.PASSED))
        self.assertIn("| Settings | `Show Settings: True, VK_NUMPAD8` |", text)

    def test_the_renderer_is_named_with_what_was_asked_of_it(self):
        self.assertIn("| Renderer | GDI |", scenario.render_markdown(self.report(self.PASSED)))
        text = scenario.render_markdown(self.report(self.PASSED, renderer="d2gl", window=[1612, 840],
                                                    d2gl={"Feature.hd_text": "true"}))
        self.assertIn("| Renderer | D2GL, in a 1612x840 window<br>`Feature.hd_text=true` |", text)
        text = scenario.render_markdown(self.report(self.PASSED, renderer="d2gl", window=[1344, 700], d2gl={},
                                                    d2gl_version="1.3.3.4"))
        self.assertIn("| Renderer | D2GL 1.3.3.4, in a 1344x700 window |", text)

    def test_a_near_miss_is_listed_under_its_colour(self):
        records = copy.deepcopy(self.PASSED)
        records[1].update(outcome="failed", found=[], near_misses=[SETTINGS_TEXT],
                          evidence=["02-x.png", "02-x.marked.png"])
        text = scenario.render_markdown(self.report(records))
        self.assertIn("![02-x.marked.png](02-x.marked.png)\n\nUnmarked: [02-x.png](02-x.png)", text)
        self.assertNotIn("![02-x.png]", text)
        self.assertIn("Found 0.\n\nWhat read most like it, outlined in yellow:\n- text \"Settings\"", text)

    def test_an_aimed_action_says_what_it_found_and_where_it_went(self):
        steps = [{"do": [{"click": {"text": "Settings"}}, "wait:0.5"]}]
        records = [{"index": 1, "outcome": "done",
                    "aimed": [{"action": 'click (text "Settings")', "found": SETTINGS_TEXT, "at": [264, 555]}]}]
        text = scenario.render_markdown(self.report(records, steps=steps))
        self.assertIn('### 1. do click (text "Settings") `wait:0.5` (done)', text)
        self.assertIn('- click (text "Settings") found text "Settings" at 238,550 52x10, font 0, colour 0,'
                      " and went to 264,555", text)

    def test_what_a_check_measured_against_and_kept_is_listed(self):
        records = copy.deepcopy(self.PASSED)
        records[1].update(related=[CODEX_TEXT], kept_as="title", evidence=["02-x.png"])
        text = scenario.render_markdown(self.report(records))
        self.assertIn("Measured against, outlined in cyan:\n- " + scenario.describe_item(CODEX_TEXT), text)
        self.assertIn("Kept as `title` for the checks after it.", text)

    def baseline_report(self, **judged):
        steps = [{"check": "the window is as it was", "baseline": "settings", "inside": [0, 0, 460, 400]}]
        records = [{"index": 1, "outcome": "failed" if judged.get("new") or judged.get("absent") else "passed",
                    "check": "the window is as it was", "drawn_items": 9, "drawlog": "01-x.drawlog.json",
                    "baseline": {"file": "AgentHarness\\baseline\\smoke\\settings.json",
                                 "inside": [0, 0, 460, 400], "items": 3, **judged},
                    "evidence": ["01-x.png"]}]
        return self.report(records, steps=steps)

    def test_a_baseline_that_holds_says_what_it_was_compared_with(self):
        text = scenario.render_markdown(self.baseline_report(gone=[], new=[]))
        self.assertIn("Compared the 3 items BH drew inside 0,0 460x400 ([draw log](01-x.drawlog.json)) with the"
                      " baseline, `AgentHarness\\baseline\\smoke\\settings.json`. They are the same.", text)

    def test_a_baseline_that_does_not_hold_lists_what_is_new_and_what_is_gone(self):
        moved = dict(CODEX_TEXT, rect=[239, 569, 38, 10])
        text = scenario.render_markdown(self.baseline_report(gone=[CODEX_TEXT], new=[moved]))
        self.assertIn("**Failed:** 1 of 1 checks do not hold.", text)
        self.assertIn('Drawn now and not in the baseline, outlined in magenta:\n- text "Codex" at 239,569', text)
        self.assertIn('not drawn now, outlined in yellow where it was:\n- text "Codex" at 238,569', text)

    def test_a_missing_baseline_says_how_one_is_recorded(self):
        text = scenario.render_markdown(self.baseline_report(absent=True))
        self.assertIn("There is no baseline at", text)
        self.assertIn("`--rebaseline` records one", text)

    def test_a_run_that_records_says_so(self):
        text = scenario.render_markdown(self.baseline_report(recorded=True))
        self.assertIn("Recorded the 3 items", text)

    def drop_report(self, **landing):
        steps = [{"drop": {"capture": "BHTests/fixtures/filter-cases.txt", "code": "rin"}, "offset": [2, 0]},
                 {"check": "the ring lies there", "item": {"code": "rin", "name": "T6 Ring"}}]
        records = [{"index": 1, "outcome": "done", "id": RING["id"], "position": [4876, 4230], "landed": True,
                    "dropped": {"capture": "BHTests\\fixtures\\filter-cases.txt", "line": 6533, "code": "rin",
                                "name": "ring"}, **landing},
                   {"index": 2, "outcome": "passed", "check": "the ring lies there", "found_items": [RING],
                    "ground_items": 2, "looked_for": 'at least one item on the ground with code "rin"',
                    "evidence": ["02-the-ring-lies-there.png"]}]
        return self.report(records, character="AgentHarness/fixtures/Hero.d2s", difficulty="hell",
                           steps=steps)

    def test_a_drop_says_what_it_was_and_where_it_landed(self):
        text = scenario.render_markdown(self.drop_report())
        self.assertIn("### 1. drop from `BHTests/fixtures/filter-cases.txt`, code `rin`, 2,0 from the character",
                      text)
        self.assertIn('`rin` "ring", recorded at line 6533 of `BHTests\\fixtures\\filter-cases.txt`, landed at'
                      ' 4876,4230 as item 2130706433.', text)
        self.assertIn("Found 1:\n- rin \"T6 Ring\" at 4876,4230, id 2130706433", text)
        self.assertIn("| Character | `AgentHarness/fixtures/Hero.d2s`, in Hell |", text)

    def test_a_drop_the_filter_hid_says_so(self):
        text = scenario.render_markdown(self.drop_report(landed=False))
        self.assertIn("did not land at 4876,4230: BH's item filter stopped it", text)

    def test_evidence_files_are_named_from_the_check(self):
        self.assertEqual(scenario.slug("The Codex button sits under Settings!"), "the-codex-button-sits-under-settings")
        self.assertEqual(scenario.slug("!!!"), "check")
        self.assertLessEqual(len(scenario.slug("word " * 30)), 40)


if __name__ == "__main__":
    unittest.main()
