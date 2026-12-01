"""The base: what it copies from the game source, and that bringing it up to
date leaves a run's files as they were.

    python -m unittest discover -s AgentHarness
"""

import io
import os
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import bhctl


class Base(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.source = Path(temp.name) / "game"
        self.source.mkdir()
        for name in bhctl.BASE_FILES + bhctl.D2GL_FILES:
            (self.source / name).write_bytes(name.encode())
        self.base = Path(temp.name) / "base"
        for patch in (mock.patch.object(bhctl, "BASE", self.base),
                      mock.patch.dict(os.environ, {bhctl.GAME_SOURCE_VARIABLE: str(self.source)})):
            patch.start()
            self.addCleanup(patch.stop)

    def change(self, name, content):
        path = self.source / name
        path.write_bytes(content)
        later = path.stat().st_mtime + 10
        os.utime(path, (later, later))

    def refresh(self):
        said = io.StringIO()
        bhctl.refresh_base(said)
        return said.getvalue()

    def test_a_new_base_is_a_copy_of_the_game_source(self):
        self.refresh()
        for name in bhctl.BASE_FILES + bhctl.D2GL_FILES:
            self.assertEqual((self.base / name).read_bytes(), name.encode())

    def test_only_what_the_game_source_changed_is_copied_again(self):
        self.refresh()
        self.change("glide3x.dll", b"a newer D2GL")
        said = self.refresh()
        self.assertEqual((self.base / "glide3x.dll").read_bytes(), b"a newer D2GL")
        self.assertIn("copying glide3x.dll", said)
        self.assertEqual(said.count("copying"), 1)
        self.assertEqual(self.refresh(), "")

    def test_a_run_keeps_the_file_it_was_made_with(self):
        self.refresh()
        run = self.base.parent / "run-glide3x.dll"
        os.link(self.base / "glide3x.dll", run)
        self.change("glide3x.dll", b"a newer D2GL")
        self.refresh()
        self.assertEqual(run.read_bytes(), b"glide3x.dll")
        self.assertEqual((self.base / "glide3x.dll").read_bytes(), b"a newer D2GL")

    def test_nothing_is_left_beside_a_file_copied_again(self):
        self.refresh()
        self.change("glide3x.dll", b"a newer D2GL")
        self.refresh()
        self.assertEqual(sorted(p.name for p in self.base.iterdir()),
                         sorted(bhctl.BASE_FILES + bhctl.D2GL_FILES))

    def test_a_source_without_the_game_files_is_refused(self):
        (self.source / "D2Client.dll").unlink()
        with self.assertRaisesRegex(bhctl.HarnessError, "lacks D2Client.dll"):
            self.refresh()


class FileVersion(unittest.TestCase):
    def test_a_dll_has_a_dotted_version(self):
        version = bhctl.file_version(Path(os.environ["SystemRoot"]) / "System32" / "kernel32.dll")
        self.assertRegex(version, r"^\d+\.\d+\.\d+\.\d+$")

    def test_a_file_that_is_no_binary_has_none(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "notes.txt"
            path.write_text("no version here")
            self.assertIsNone(bhctl.file_version(path))


if __name__ == "__main__":
    unittest.main()
