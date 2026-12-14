import unittest

import recording

GAME = {"mean": [41.0, 39.0, 33.5], "dark": 0.08}
BLACK = {"mean": [0.0, 0.0, 0.0], "dark": 1.0}
DESERT = {"mean": [64.5, 50.6, 33.9], "dark": 0.05}


def frame(ms, seen, change=None, size=(1344, 700)):
    made = {"ms": ms, "size": list(size), **seen}
    if change is not None:
        made["change"] = change
    return made


def dropped(ms):
    return {"ms": ms, "size": [1344, 700], "dropped": True}


class Spans(unittest.TestCase):
    def test_a_change_of_scene_starts_a_span_and_the_game_animating_does_not(self):
        taken = {"ms": 300.0, "frames": [frame(0.0, GAME), frame(40.0, GAME, 1.2), frame(80.0, GAME, 2.5),
                                         frame(120.0, DESERT, 38.0), frame(160.0, DESERT, 0.9)]}
        found = recording.spans(taken)
        self.assertEqual([(s["start"], s["end"], s["frames"], s["first"], s["last"]) for s in found],
                         [(0.0, 120.0, 3, 0, 2), (120.0, 300.0, 2, 3, 4)])
        self.assertEqual(found[1]["mean"], DESERT["mean"])

    def test_a_picture_held_while_nothing_is_presented_says_how_long(self):
        taken = {"ms": 900.0, "frames": [frame(0.0, GAME), frame(40.0, GAME, 1.0), frame(580.0, BLACK, 40.0),
                                         frame(602.0, DESERT, 48.0)]}
        held, black, arrived = recording.spans(taken)
        self.assertEqual((held["longest_wait"], held["end"]), (540.0, 580.0))
        self.assertEqual((black["black"], black["frames"], black["end"] - black["start"]), (True, 1, 22.0))
        self.assertEqual((arrived["black"], arrived["longest_wait"]), (False, 298.0))

    def test_a_frame_kept_without_pixels_stays_in_its_span_and_the_next_starts_one(self):
        taken = {"ms": 200.0, "frames": [frame(0.0, GAME), dropped(40.0), frame(80.0, GAME), frame(120.0, GAME, 0.5)]}
        first, second = recording.spans(taken)
        self.assertEqual((first["frames"], first["dropped"], first["first"], first["last"]), (2, 1, 0, 0))
        self.assertEqual((second["start"], second["frames"], second["first"]), (80.0, 2, 2))

    def test_a_span_of_frames_without_pixels_says_nothing_of_how_it_looked(self):
        only = recording.spans({"ms": 100.0, "frames": [dropped(10.0), dropped(50.0)]})
        self.assertEqual(len(only), 1)
        self.assertEqual((only[0]["first"], only[0]["frames"], only[0]["dropped"]), (None, 2, 2))
        self.assertNotIn("mean", only[0])

    def test_another_size_starts_a_span(self):
        taken = {"ms": 100.0, "frames": [frame(0.0, BLACK, size=(800, 600)), frame(40.0, BLACK, size=(1344, 700))]}
        self.assertEqual(len(recording.spans(taken)), 2)

    def test_turning_black_starts_a_span_however_little_the_picture_changes(self):
        loading = dict(BLACK, mean=[2.0, 2.0, 2.0], dark=0.93)
        taken = {"ms": 200.0, "frames": [frame(0.0, loading), frame(40.0, loading, 0.4), frame(80.0, BLACK, 3.1),
                                         frame(120.0, loading, 3.1)]}
        self.assertEqual([(s["start"], s["black"]) for s in recording.spans(taken)],
                         [(0.0, False), (80.0, True), (120.0, False)])

    def test_black_is_all_but_a_few_pixels(self):
        loading = dict(BLACK, dark=0.93)
        taken = {"ms": 100.0, "frames": [frame(0.0, loading)]}
        self.assertFalse(recording.spans(taken)[0]["black"])


if __name__ == "__main__":
    unittest.main()
