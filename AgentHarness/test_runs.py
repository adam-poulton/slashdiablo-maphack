"""Runs: whose they are, when one is over, and what teardown and sweep take.

    python -m unittest discover -s AgentHarness
"""

import contextlib
import io
import json
import os
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path
from unittest import mock

import bhctl

OTHER = Path(r"C:\elsewhere\worktree")
LONG_AGO = 2 * bhctl.SWEEP_GRACE_SECONDS


class Runs(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.runs = Path(temp.name) / "runs"
        self.runs.mkdir()
        # Not the machine's own, which hold the registry of runs in use.
        for patch in (mock.patch.object(bhctl, "RUNS", self.runs),
                      mock.patch.object(bhctl, "RUNS_KEY", r"Software\BHAgent\test-runs")):
            patch.start()
            self.addCleanup(patch.stop)

    def process(self):
        """A process to stand for a launcher, which answers no stop event."""
        process = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)"])
        self.addCleanup(process.wait)
        self.addCleanup(process.kill)
        return process

    def launched(self, process):
        """What a run records of its launcher."""
        return {"launcher": process.pid, "started": bhctl.process_started(int(process._handle))}

    def sandbox(self, run_id, worktree=bhctl.REPO, launcher=None, started=None, age=0):
        path = self.runs / run_id
        (path / "Save").mkdir(parents=True)
        (path / bhctl.SANDBOX_MARKER).write_text(run_id)
        (path / bhctl.SANDBOX_FILE).write_text(
            json.dumps({"renderer": "gdi", **({"worktree": str(worktree)} if worktree else {})}))
        (path / "Save" / "Agent.d2s").write_text("a save")
        if launcher:
            (path / bhctl.RUN_FILE).write_text(
                json.dumps({"game": 0, **self.launched(launcher), **({"started": started} if started else {})}))
        then = time.time() - age
        for entry in [*path.rglob("*"), path]:
            os.utime(entry, (then, then))
        return path

    def ended(self):
        process = self.process()
        process.kill()
        process.wait()
        return process

    def command(self, *argv):
        """What a command line exits with and says."""
        said = io.StringIO()
        with mock.patch.object(sys, "argv", ["bhctl.py", *argv]), \
                contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
            try:
                bhctl.main()
            except SystemExit as stopped:
                return stopped.code, said.getvalue()
        return 0, said.getvalue()


class Ownership(Runs):
    def test_teardown_leaves_another_worktrees_run_running(self):
        process = self.process()
        path = self.sandbox("theirs", OTHER, process)
        code, said = self.command("teardown", "theirs")
        self.assertEqual(code, 1)
        self.assertIn(str(OTHER), said)
        self.assertIsNone(process.poll())
        self.assertTrue((path / "Save" / "Agent.d2s").exists())

    def test_teardown_takes_another_worktrees_run_when_told_to(self):
        process = self.process()
        path = self.sandbox("theirs", OTHER, process)
        self.assertEqual(self.command("teardown", "theirs", "--other-worktree")[0], 0)
        self.assertIsNotNone(process.wait(10))
        self.assertFalse(path.exists())

    def test_teardown_takes_this_worktrees_run(self):
        process = self.process()
        path = self.sandbox("ours", launcher=process)
        self.assertEqual(self.command("teardown", "ours")[0], 0)
        self.assertIsNotNone(process.wait(10))
        self.assertFalse(path.exists())

    def test_every_command_that_changes_a_run_refuses_another_worktrees(self):
        self.sandbox("theirs", OTHER)
        for argv in (["launch", "theirs"], ["enter", "theirs"], ["drop", "theirs", "--packet", "00"],
                     ["session", "theirs", "log.jsonl"], ["input", "theirs", "key:enter"],
                     ["leave", "theirs"], ["close", "theirs"], ["teardown", "theirs"]):
            with self.subTest(argv[0]):
                code, said = self.command(*argv)
                self.assertEqual(code, 1)
                self.assertIn("not this worktree's run", said)

    def test_another_worktrees_run_can_be_looked_at(self):
        self.sandbox("theirs", OTHER)
        code, said = self.command("status", "theirs")
        self.assertEqual(code, 0)
        self.assertFalse(json.loads(said)["running"])

    def test_a_run_that_names_no_worktree_is_not_ours(self):
        path = self.sandbox("unnamed", worktree=None)
        self.assertEqual(self.command("teardown", "unnamed")[0], 1)
        self.assertTrue(path.exists())

    def test_runs_lists_this_worktrees_alone_unless_asked(self):
        self.sandbox("1-ours", launcher=self.process())
        self.sandbox("2-theirs", OTHER)
        ours = json.loads(self.command("runs")[1])
        self.assertEqual([(run["id"], run["running"]) for run in ours], [("1-ours", True)])
        self.assertEqual(ours[0]["folder"], str(self.runs / "1-ours"))
        everyones = json.loads(self.command("runs", "--all")[1])
        self.assertEqual([run["worktree"] for run in everyones], [str(bhctl.REPO), str(OTHER)])


class Launcher(Runs):
    def test_a_run_is_over_when_its_launcher_has_exited(self):
        self.assertTrue(bhctl.running(self.launched(self.process())))
        self.assertFalse(bhctl.running(self.launched(self.ended())))

    def test_a_later_process_given_the_launchers_id_is_left_alone(self):
        process = self.process()
        path = self.sandbox("ours", launcher=process, started=time.time() - LONG_AGO)
        self.assertFalse(bhctl.running(bhctl.read_run(path)))
        bhctl.teardown("ours")
        self.assertIsNone(process.poll())
        self.assertFalse(path.exists())


class Teardown(Runs):
    def test_one_stopped_by_a_file_in_use_can_be_run_again(self):
        path = self.sandbox("ours")
        delete_file = bhctl.delete_file

        def in_use(file):
            if file.name == "Agent.d2s":
                raise PermissionError("in use")
            delete_file(file)

        with mock.patch.object(bhctl, "delete_file", in_use), self.assertRaises(PermissionError):
            bhctl.teardown("ours")
        self.assertEqual(bhctl.owner_of(path), bhctl.REPO)
        bhctl.teardown("ours")
        self.assertFalse(path.exists())

    def test_one_that_has_gone_is_not_said_to_be_torn_down(self):
        self.assertEqual(self.command("teardown", "gone"), (0, "no sandbox gone: nothing to tear down\n"))

    def test_a_folder_that_is_no_sandbox_has_nothing_stopped(self):
        process = self.process()
        path = self.sandbox("broken", launcher=process)
        (path / bhctl.SANDBOX_MARKER).unlink()
        self.assertEqual(self.command("teardown", "broken")[0], 1)
        self.assertIsNone(process.poll())

    def test_a_folder_that_is_no_sandbox_is_kept(self):
        (self.runs / "notes").mkdir()
        with self.assertRaisesRegex(bhctl.HarnessError, "not a sandbox"):
            bhctl.teardown("notes")
        self.assertTrue((self.runs / "notes").exists())


class Sweep(Runs):
    def test_takes_this_worktrees_run_as_soon_as_its_game_has_ended(self):
        self.sandbox("ours", launcher=self.ended())
        self.assertEqual(bhctl.sweep(), (["ours"], {}))

    def test_leaves_a_running_game_however_old(self):
        self.sandbox("ours", launcher=self.process(), age=LONG_AGO)
        self.sandbox("theirs", OTHER, self.process(), age=LONG_AGO)
        self.assertEqual(bhctl.sweep(), ([], {}))

    def test_takes_another_worktrees_ended_run_only_once_it_is_old(self):
        self.sandbox("new", OTHER, self.ended())
        self.sandbox("old", OTHER, self.ended(), started=time.time() - LONG_AGO, age=LONG_AGO)
        self.assertEqual(bhctl.sweep(), (["old"], {}))

    def test_a_file_the_game_wrote_lately_keeps_another_worktrees_run(self):
        path = self.sandbox("theirs", OTHER, self.ended(), age=LONG_AGO)
        (path / "Save" / "Agent.d2s").write_text("saved as the game closed")
        self.assertEqual(bhctl.sweep(), ([], {}))

    def test_leaves_a_sandbox_not_launched_yet(self):
        self.sandbox("new")
        self.sandbox("old", age=LONG_AGO)
        self.assertEqual(bhctl.sweep(), (["old"], {}))

    def test_goes_on_past_one_it_cannot_take(self):
        broken = self.sandbox("1-broken", age=LONG_AGO)
        (broken / bhctl.SANDBOX_MARKER).unlink()
        then = time.time() - LONG_AGO
        os.utime(broken, (then, then))
        self.sandbox("2-ours", launcher=self.ended())
        swept, failed = bhctl.sweep()
        self.assertEqual(swept, ["2-ours"])
        self.assertIn("not a sandbox", failed["1-broken"])


if __name__ == "__main__":
    unittest.main()
