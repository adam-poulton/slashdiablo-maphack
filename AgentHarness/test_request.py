"""Asking the driver: a request waits for the pipe, and is sent once.

    python -m unittest discover -s AgentHarness
"""

import ctypes
import ctypes.wintypes as wt
import itertools
import json
import os
import threading
import time
import unittest

import bhctl

PIPE_ACCESS_DUPLEX = 0x3
BUFFER_BYTES = 4096
ERROR_INVALID_NAME = 123

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
kernel32.CreateNamedPipeW.restype = wt.HANDLE
kernel32.CreateNamedPipeW.argtypes = [wt.LPCWSTR] + [wt.DWORD] * 6 + [ctypes.c_void_p]
kernel32.ConnectNamedPipe.argtypes = [wt.HANDLE, ctypes.c_void_p]
kernel32.DisconnectNamedPipe.argtypes = [wt.HANDLE]
kernel32.FlushFileBuffers.argtypes = [wt.HANDLE]
kernel32.CloseHandle.argtypes = [wt.HANDLE]
kernel32.ReadFile.argtypes = [wt.HANDLE, ctypes.c_void_p, wt.DWORD, ctypes.POINTER(wt.DWORD), ctypes.c_void_p]
kernel32.WriteFile.argtypes = kernel32.ReadFile.argtypes

numbers = itertools.count()


class Driver:
    """The driver's end of the pipe: one instance, as the game's BH makes it, so
    a second client finds it busy."""

    def __init__(self):
        self.game = f"test-{os.getpid()}-{next(numbers)}"
        self.received = []
        self.path = rf"\\.\pipe\bhagent-{self.game}"
        self.pipe = kernel32.CreateNamedPipeW(self.path, PIPE_ACCESS_DUPLEX, 0, 1, BUFFER_BYTES, BUFFER_BYTES, 0, None)
        if self.pipe == bhctl.INVALID_HANDLE:
            raise ctypes.WinError(ctypes.get_last_error())

    def occupy(self):
        """Another client, which has the pipe until it is freed."""
        self.client = open(self.path, "r+b", buffering=0)

    def free(self):
        self.client.close()
        kernel32.DisconnectNamedPipe(self.pipe)

    def serve(self, answer):
        """Takes one request and sends the answer's bytes, then hangs up."""
        kernel32.ConnectNamedPipe(self.pipe, None)
        data = ctypes.create_string_buffer(BUFFER_BYTES)
        count = wt.DWORD()
        if kernel32.ReadFile(self.pipe, data, BUFFER_BYTES, ctypes.byref(count), None):
            self.received.append(json.loads(data.raw[:count.value]))
            kernel32.WriteFile(self.pipe, answer, len(answer), ctypes.byref(count), None)
            kernel32.FlushFileBuffers(self.pipe)
        kernel32.DisconnectNamedPipe(self.pipe)


class Request(unittest.TestCase):
    def setUp(self):
        self.driver = Driver()
        self.addCleanup(kernel32.CloseHandle, self.driver.pipe)

    def in_background(self, work):
        thread = threading.Thread(target=work, daemon=True)
        thread.start()
        self.addCleanup(self.finish, thread)

    def finish(self, thread):
        """Ends a driver still waiting for a client, whose pipe cannot be closed
        until it has had one."""
        while thread.is_alive():
            try:
                open(self.driver.path, "r+b", buffering=0).close()
            except OSError:
                pass
            thread.join(0.05)

    def request(self, timeout):
        return bhctl.request({"game": self.driver.game}, {"cmd": "state"}, timeout)

    def test_a_request_is_answered(self):
        self.in_background(lambda: self.driver.serve(b'{"ok": true, "screen": "game"}\n'))
        self.assertEqual(self.request(5)["screen"], "game")

    def test_a_busy_pipe_is_waited_for(self):
        self.driver.occupy()

        def free_then_serve():
            time.sleep(0.3)
            self.driver.free()
            self.driver.serve(b'{"ok": true, "screen": "game"}\n')

        self.in_background(free_then_serve)
        self.assertEqual(self.request(5)["screen"], "game")
        self.assertEqual(self.driver.received, [{"cmd": "state"}])

    def test_a_pipe_busy_until_the_timeout_is_said_to_be(self):
        self.driver.occupy()
        self.addCleanup(self.driver.free)
        began = time.time()
        with self.assertRaisesRegex(RuntimeError, "busy"):
            self.request(0.3)
        self.assertGreaterEqual(time.time() - began, 0.3)

    def test_a_pipe_nobody_serves_has_no_answer(self):
        self.assertIsNone(bhctl.request({"game": "test-nobody"}, {"cmd": "state"}, 0.1))

    def test_a_request_left_unanswered_is_not_sent_again(self):
        self.in_background(lambda: self.driver.serve(b""))
        with self.assertRaisesRegex(RuntimeError, "without answering"):
            self.request(1)
        self.assertEqual(self.driver.received, [{"cmd": "state"}])

    def test_any_other_failure_to_open_is_raised(self):
        with self.assertRaises(OSError) as raised:
            bhctl.open_pipe(r"C:\|")
        self.assertEqual(raised.exception.winerror, ERROR_INVALID_NAME)


if __name__ == "__main__":
    unittest.main()
