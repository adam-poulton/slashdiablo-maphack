"""Reads the samples of a recording taken with --samples: where each thread's
time went between two moments of it.

    python AgentHarness\\samples.py FOLDER [--name recording] [--from MS] [--to MS] [--thread ID]
                                     [--tree] [--min PCT] [--focus TEXT] [--depth N] [--top N]

Times are on the recording's clock, as recording.json gives them. With no
--from, the window starts when the first mouse button of the input came up.

For each thread it lists the functions the time was spent in (exclusive), the
functions it was spent under (inclusive), and with --tree the calls as a tree.
A sample stands for the time until the thread's next one. A thread that had not
run since the sample before was waiting, and is listed under what it waited in.

A function of BH is named from the PDB beside AgentRelease\\BH.dll, so the build
must be the one the recording was taken with. A function of the game is named
by its export, by the name BH/D2Ptrs.h gives its address, or as Module+RVA of
where it starts. The driver keeps every word of a stack that points just past a
call, and a chain of calls is read out of those: a word is kept when the call
before it can have led to the function above. Calls through a register or a
table cannot be checked that way, so a chain may hold a stale frame.
"""
import argparse
import bisect
import collections
import ctypes
import json
import re
import struct
from pathlib import Path

import pefile

BASE = Path.home() / ".bhagent" / "base"
REPO = Path(__file__).resolve().parent.parent


class Module:
    def __init__(self, entry):
        self.name = entry["name"]
        self.base = entry["base"]
        self.size = entry["size"]
        self.path = self.find(entry["path"])
        self.pe = None
        self.image = None
        self.exec_ranges = []
        self.starts = []
        self.names = {}
        self.loaded = False

    def find(self, path):
        p = Path(path)
        low = p.name.lower()
        if low == "bh.dll":
            return REPO / "AgentRelease" / "BH.dll"
        if ".bhagent" in str(p).lower():
            cand = BASE / p.name
            return cand if cand.exists() else p
        # A 32-bit process's system32 is SysWOW64.
        s = str(p)
        if "\\system32\\" in s.lower():
            wow = Path(re.sub(r"(?i)\\system32\\", r"\\SysWOW64\\", s))
            if wow.exists():
                return wow
        return p

    def load(self):
        if self.loaded:
            return
        self.loaded = True
        try:
            self.pe = pefile.PE(str(self.path), fast_load=True)
        except (OSError, pefile.PEFormatError):
            return
        self.image = self.pe.get_memory_mapped_image()
        for section in self.pe.sections:
            if section.Characteristics & 0x20000000:
                self.exec_ranges.append((section.VirtualAddress, section.VirtualAddress + section.Misc_VirtualSize))
        self.pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXPORT"],
                                                    pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IMPORT"]])
        self.system = "\\windows\\" in str(self.path).lower()
        self.exports = {}
        self.imports = {}
        image_base = self.pe.OPTIONAL_HEADER.ImageBase
        for entry in getattr(self.pe, "DIRECTORY_ENTRY_IMPORT", []):
            dll = entry.dll.decode().lower()
            for imp in entry.imports:
                self.imports[imp.address - image_base] = (dll, imp.name.decode() if imp.name else imp.ordinal)
        starts = set()
        if hasattr(self.pe, "DIRECTORY_ENTRY_EXPORT"):
            for symbol in self.pe.DIRECTORY_ENTRY_EXPORT.symbols:
                if symbol.address and not symbol.forwarder:
                    self.exports[symbol.ordinal] = symbol.address
                    if symbol.name:
                        self.exports[symbol.name.decode()] = symbol.address
                if symbol.address:
                    starts.add(symbol.address)
                    self.names[symbol.address] = symbol.name.decode() if symbol.name else f"#{symbol.ordinal}"
        # Call targets that look like the start of a function.
        image = self.image
        for lo, hi in self.exec_ranges:
            hi = min(hi, len(image) - 5)
            at = image.find(b"\xE8", lo)
            while 0 <= at < hi:
                target = at + 5 + struct.unpack_from("<i", image, at + 1)[0]
                if any(l <= target < h for l, h in self.exec_ranges):
                    before = image[target - 1] if target > 0 else 0xCC
                    if target % 16 == 0 or before in (0xCC, 0x90, 0xC3) or image[target - 3] == 0xC2:
                        starts.add(target)
                at = image.find(b"\xE8", at + 1)
        self.starts = sorted(starts)

    def executable(self, rva):
        return any(lo <= rva < hi for lo, hi in self.exec_ranges)

    def after_call(self, rva):
        image = self.image
        if rva < 7 or rva >= len(image):
            return False
        if image[rva - 5] == 0xE8:
            return True
        b = image
        if b[rva - 2] == 0xFF and (b[rva - 1] & 0x38) == 0x10 and (b[rva - 1] & 0xC0) in (0xC0, 0x00) and (b[rva - 1] & 7) not in (4, 5):
            return True
        if b[rva - 3] == 0xFF and (b[rva - 2] & 0xF8) == 0x50:
            return True
        if b[rva - 3] == 0xFF and b[rva - 2] == 0x14:
            return True
        if b[rva - 6] == 0xFF and (b[rva - 5] == 0x15 or (b[rva - 5] & 0xF8) == 0x90):
            return True
        if b[rva - 4] == 0xFF and b[rva - 3] == 0x54:
            return True
        if b[rva - 7] == 0xFF and b[rva - 6] == 0x94:
            return True
        return False

    def call_target(self, rva):
        """Where the call ending at rva goes: ("rva", target) in this module,
        ("import", dll, name or ordinal), or None for one that cannot be read off
        the instruction."""
        image = self.image
        image_base = self.pe.OPTIONAL_HEADER.ImageBase
        if image[rva - 5] == 0xE8:
            target = rva + struct.unpack_from("<i", image, rva - 4)[0]
            if not self.executable(target):
                return None
            if image[target] == 0xFF and image[target + 1] == 0x25:
                slot = struct.unpack_from("<I", image, target + 2)[0] - image_base
                return ("import",) + self.imports[slot] if slot in self.imports else None
            return ("rva", target)
        if image[rva - 6] == 0xFF and image[rva - 5] == 0x15:
            slot = struct.unpack_from("<I", image, rva - 4)[0] - image_base
            return ("import",) + self.imports[slot] if slot in self.imports else None
        return None

    def function(self, rva):
        i = bisect.bisect_right(self.starts, rva) - 1
        if i < 0:
            return None
        return self.starts[i]


class Symbols:
    """dbghelp over the modules that have a PDB beside them."""

    def __init__(self):
        self.dbghelp = ctypes.WinDLL("dbghelp")
        self.handle = ctypes.c_void_p(0x5A5A)
        self.dbghelp.SymSetOptions(0x2 | 0x4 | 0x10)  # UNDNAME | DEFERRED_LOADS | LOAD_LINES
        self.dbghelp.SymInitializeW.argtypes = [ctypes.c_void_p, ctypes.c_wchar_p, ctypes.c_bool]
        self.dbghelp.SymInitializeW(self.handle, None, False)
        self.dbghelp.SymLoadModuleExW.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_wchar_p, ctypes.c_wchar_p,
                                                  ctypes.c_uint64, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint32]
        self.dbghelp.SymLoadModuleExW.restype = ctypes.c_uint64
        self.dbghelp.SymFromAddrW.argtypes = [ctypes.c_void_p, ctypes.c_uint64, ctypes.POINTER(ctypes.c_uint64),
                                              ctypes.c_void_p]
        self.loaded = {}

    def load(self, module):
        if module.name in self.loaded:
            return self.loaded[module.name]
        ok = False
        if module.path.with_suffix(".pdb").exists():
            ok = bool(self.dbghelp.SymLoadModuleExW(self.handle, None, str(module.path), None, module.base,
                                                    module.size, None, 0))
        self.loaded[module.name] = ok
        return ok

    def name(self, address):
        buffer = ctypes.create_string_buffer(88 + 2 * 512)
        struct.pack_into("<II", buffer, 0, 88, 0)
        struct.pack_into("<I", buffer, 80, 512)  # MaxNameLen
        displacement = ctypes.c_uint64(0)
        if not self.dbghelp.SymFromAddrW(self.handle, address, ctypes.byref(displacement), buffer):
            return None
        length = struct.unpack_from("<I", buffer, 76)[0]
        return ctypes.wstring_at(ctypes.addressof(buffer) + 84, length)


def d2ptrs():
    """Names BH gives the game's functions: (dll, rva) -> name."""
    names = {}
    text = (REPO / "BH" / "D2Ptrs.h").read_text(errors="replace")
    for match in re.finditer(r"FUNCPTR\((\w+),\s*(\w+),[^\n]*?,\s*(-?0x[0-9A-Fa-f]+|-?\d+)\s*,\s*(-?0x[0-9A-Fa-f]+|-?\d+)\s*\)", text):
        dll, name, a, _ = match.groups()
        names[(dll.lower(), int(a, 0))] = name
    for match in re.finditer(r"ASMPTR\((\w+),\s*(\w+),\s*(-?0x[0-9A-Fa-f]+)\s*,", text):
        dll, name, a = match.groups()
        names[(dll.lower(), int(a, 0))] = name
    return names


class Placer:
    def __init__(self, modules):
        self.modules = sorted((Module(m) for m in modules), key=lambda m: m.base)
        self.bases = [m.base for m in self.modules]
        self.symbols = Symbols()
        self.ptrs = d2ptrs()
        self.cache = {}

    def module(self, address):
        i = bisect.bisect_right(self.bases, address) - 1
        if i < 0:
            return None
        m = self.modules[i]
        if address >= m.base + m.size:
            return None
        m.load()
        return m

    def place(self, address, returning):
        """The function an address is in, as text, or None for one that is no code
        (or, for a return address, does not follow a call)."""
        key = (address, returning)
        if key in self.cache:
            return self.cache[key]
        result = None
        m = self.module(address)
        if m and m.image is not None:
            rva = address - m.base
            if m.executable(rva) and (not returning or m.after_call(rva)):
                result = self.label(m, rva)
        elif m is None and not returning:
            result = f"?{address:08X}"
        self.cache[key] = result
        return result

    def by_name(self, name):
        for m in self.modules:
            if m.name.lower() == name:
                m.load()
                return m
        return None

    def explains(self, m, rva, current):
        """Whether the call ending at rva of m can be what led to current."""
        target = m.call_target(rva)
        if target is None:
            return True
        if target[0] == "rva":
            at = m.base + target[1]
            return at <= current < at + 0x6000
        to = self.by_name(target[1])
        inner = self.module(current)
        if to is None or inner is None:
            return True
        if to.system:
            # Windows forwards between its own modules.
            return inner.system
        at = to.exports.get(target[2])
        if at is None:
            return inner is to
        return to.base + at <= current < to.base + at + 0x6000

    def chain(self, eip, stack):
        """The calls that led to eip, innermost first: the return addresses that
        a call to the function above them explains."""
        frames = [eip]
        current = eip
        for value in stack:
            m = self.module(value)
            if not m or m.image is None:
                continue
            rva = value - m.base
            if not m.executable(rva) or not m.after_call(rva):
                continue
            if not self.explains(m, rva, current):
                continue
            frames.append(value)
            current = value
        return frames

    def label(self, m, rva):
        if self.symbols.load(m):
            name = self.symbols.name(m.base + rva)
            if name:
                return f"{m.name}!{name}"
        start = m.function(rva)
        if start is None:
            return f"{m.name}+{rva:X}"
        short = m.name.rsplit(".", 1)[0]
        name = m.names.get(start) or self.ptrs.get((short.lower(), start))
        if name:
            return f"{short}!{name}"
        return f"{short}+{start:X}"


def read_samples(path):
    data = Path(path).read_bytes()
    if data[:8] != b"BHSAMPL1":
        raise SystemExit(f"{path} is not a file of samples")
    size, words = struct.unpack_from("<II", data, 8)
    samples = []
    for at in range(16, len(data) - size + 1, size):
        ms, thread, ran, eip, esp, ebp, count = struct.unpack_from("<dIIIIII", data, at)
        stack = struct.unpack_from(f"<{count}I", data, at + 32)
        samples.append((ms, thread, ran, eip, stack))
    return samples


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder")
    parser.add_argument("--name", default="recording")
    parser.add_argument("--from", dest="start", type=float)
    parser.add_argument("--to", dest="end", type=float)
    parser.add_argument("--thread", type=int)
    parser.add_argument("--tree", action="store_true")
    parser.add_argument("--min", type=float, default=2.0)
    parser.add_argument("--focus")
    parser.add_argument("--depth", type=int, default=40)
    parser.add_argument("--top", type=int, default=45)
    args = parser.parse_args()

    folder = Path(args.folder)
    taken = json.loads((folder / f"{args.name}.json").read_text())
    samples = read_samples(folder / f"{args.name}-samples.bin")
    placer = Placer(json.loads((folder / f"{args.name}-modules.json").read_text()))
    ups = [e["ms"] for e in taken["events"] if e["input"] == "left up"]
    start = args.start if args.start is not None else (ups[0] if ups else 0)
    end = args.end if args.end is not None else samples[-1][0]

    by_thread = collections.defaultdict(list)
    for sample in samples:
        by_thread[sample[1]].append(sample)
    game = max(by_thread, key=lambda t: sum(1 for s in by_thread[t] if not s[2]) * 1000 + len(by_thread[t]))

    print(f"window {start:.1f} to {end:.1f} ms ({end - start:.1f} ms); {len(samples)} samples, game thread {game}")
    for thread, rows in sorted(by_thread.items(), key=lambda kv: -len(kv[1])):
        if args.thread and thread != args.thread:
            continue
        # A sample stands for the time until the thread's next one, at most 4 ms.
        weighted = []
        for i, (ms, _, ran, eip, stack) in enumerate(rows):
            if ms < start or ms > end:
                continue
            nxt = rows[i + 1][0] if i + 1 < len(rows) else ms + 1.5
            weighted.append((min(nxt - ms, 4.0), ran, eip, stack))
        total = sum(w for w, *_ in weighted)
        if total < 3:
            continue
        ran_ms = sum(w for w, ran, *_ in weighted if ran)
        print(f"\n== thread {thread}{' (game)' if thread == game else ''}: {len(weighted)} samples, {total:.0f} ms, "
              f"ran {ran_ms:.0f} ms, waited {total - ran_ms:.0f} ms")
        exclusive = collections.Counter()
        inclusive = collections.Counter()
        tree = {}
        for weight, ran, eip, stack in weighted:
            chain = placer.chain(eip, stack)
            frames = [placer.place(chain[0], False) or f"?{eip:08X}"]
            for value in chain[1:]:
                label = placer.place(value, True)
                if label and label != frames[-1]:
                    frames.append(label)
            if not ran:
                frames.insert(0, "(waiting)")
            if args.focus and not any(args.focus.lower() in f.lower() for f in frames):
                continue
            exclusive[frames[0] if ran else frames[1] + " (waiting)"] += weight
            for label in set(frames):
                inclusive[label] += weight
            node = tree
            for label in reversed(frames[: args.depth]):
                entry = node.setdefault(label, [0.0, {}])
                entry[0] += weight
                node = entry[1]
        print("  -- exclusive")
        for label, weight in exclusive.most_common(args.top):
            if weight * 100 / total < args.min / 4:
                break
            print(f"  {weight:7.1f} ms {weight * 100 / total:5.1f}%  {label}")
        print("  -- inclusive")
        for label, weight in inclusive.most_common(args.top):
            if weight * 100 / total < args.min:
                break
            print(f"  {weight:7.1f} ms {weight * 100 / total:5.1f}%  {label}")
        if args.tree:
            print("  -- tree")

            def show(node, depth):
                for label, (weight, children) in sorted(node.items(), key=lambda kv: -kv[1][0]):
                    if weight * 100 / total < args.min:
                        continue
                    print(f"  {weight:7.1f} {'  ' * depth}{label}")
                    show(children, depth + 1)

            show(tree, 0)


if __name__ == "__main__":
    main()
