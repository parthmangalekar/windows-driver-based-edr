"""Exercise the driver's C constructor from x64 Developer PowerShell."""

import ctypes as ct
from pathlib import Path
import shutil
import struct
import subprocess
import unittest


ROOT = Path(__file__).resolve().parents[1]
PID = 0x123456789ABCDEF0
PARENT = 0xFEDCBA9876543210
TIME = 133700000000000001
CREATE, TERMINATE = 1, 2
HAS_PARENT, TRUNCATED, EXACT = 1, 2, 4
SIZE = 552


class UnicodeString(ct.Structure):
    _fields_ = [("length", ct.c_uint16), ("maximum", ct.c_uint16),
                ("buffer", ct.c_void_p)]


def name(text):
    raw = text.encode("utf-16-le", errors="surrogatepass")
    storage = ct.create_string_buffer(raw, max(2, len(raw)))
    return UnicodeString(len(raw), len(raw), ct.cast(storage, ct.c_void_p))


class ProcessEventTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if ct.sizeof(ct.c_void_p) != 8 or not shutil.which("cl.exe"):
            raise RuntimeError("Use 64-bit Python in x64 Developer PowerShell with MSVC")
        build = ROOT / "tests" / "build"
        build.mkdir(exist_ok=True)
        subprocess.run([
            "cl.exe", "/nologo", "/W4", "/WX", "/O2", "/LD", "/DEDR_USER_MODE_TEST",
            str(ROOT / "driver" / "ProcessEvent.c"), "/link", "/MACHINE:X64",
            "/EXPORT:EdrBuildProcessEvent", "/OUT:ProcessEvent.dll",
        ], cwd=build, check=True)
        cls.dll = ct.CDLL(str(build / "ProcessEvent.dll"))
        cls.construct = cls.dll.EdrBuildProcessEvent
        cls.construct.argtypes = [ct.c_void_p, ct.c_uint16, ct.c_uint64, ct.c_int64,
                                  ct.c_uint64, ct.POINTER(UnicodeString), ct.c_ubyte]
        cls.construct.restype = ct.c_ubyte

    def check_event(self, kind=CREATE, parent=0, image=None, exact=False,
                    timestamp=TIME, flags=0, retained="", valid=True):
        # Eight-byte guards keep the destination aligned and catch adjacent writes.
        guard = b"\xa5" * 8
        storage = ct.create_string_buffer(b"\xa5" * (SIZE + 16), SIZE + 16)
        result = self.construct(ct.byref(storage, 8), kind, PID, timestamp,
                                parent, image, exact)
        self.assertEqual(result, valid)
        expected = bytes(SIZE)
        if valid:
            raw = retained.encode("utf-16-le")
            expected = struct.pack("<HHHHQQq520s", 1, kind, flags, len(raw), PID,
                                   parent if flags & HAS_PARENT else 0, timestamp, raw)
        self.assertEqual(storage.raw, guard + expected + guard)

    def test_missing_metadata(self):
        self.check_event(exact=True)

    def test_parent_without_image(self):
        self.check_event(parent=PARENT, flags=HAS_PARENT)

    def test_exact_name_and_parent(self):
        image = name("sample.exe")
        self.check_event(parent=PARENT, image=image, exact=True,
                         flags=HAS_PARENT | EXACT, retained="sample.exe")

    def test_partial_source_without_parent(self):
        self.check_event(image=name("partial"), retained="partial")

    def test_termination_ignores_metadata(self):
        self.check_event(TERMINATE, PARENT, name("ignored"), True)

    def test_timestamp_limits(self):
        for value in (0, -(2**63), 2**63 - 1):
            with self.subTest(timestamp=value):
                self.check_event(timestamp=value)

    def test_invalid_types_clear_output(self):
        for kind in (0, 3, 65535):
            with self.subTest(kind=kind):
                self.check_event(kind, PARENT, name("ignored"), True, valid=False)

    def test_null_destination(self):
        self.assertEqual(self.construct(None, CREATE, PID, TIME, 0, None, False), 0)

    def test_empty_name(self):
        self.check_event(image=name(""), exact=True)

    def test_null_buffer(self):
        self.check_event(image=UnicodeString(2, 2, None), exact=True)

    def test_odd_length(self):
        image = name("ab")
        image.length = 3
        self.check_event(image=image, exact=True)

    def test_length_exceeds_maximum(self):
        image = name("ab")
        image.maximum = 2
        self.check_event(image=image, exact=True)

    def test_counted_name(self):
        image = name("a\0bignored")
        image.length = 6
        self.check_event(image=image, retained="a\0b")

    def test_capacity_boundaries(self):
        for units in (259, 260, 261, 32767):
            with self.subTest(units=units):
                text = "a" * units
                flag = EXACT if units <= 260 else TRUNCATED
                self.check_event(parent=PARENT, image=name(text), exact=True,
                                 flags=HAS_PARENT | flag, retained=text[:260])

    def test_surrogate_pair_fits(self):
        text = "x" * 258 + "\U0001f600"
        self.check_event(image=name(text), exact=True, flags=EXACT, retained=text)

    def test_surrogate_pair_straddles_cut(self):
        prefix = "x" * 259
        self.check_event(image=name(prefix + "\U0001f600"), exact=True,
                         flags=TRUNCATED, retained=prefix)

    def test_invalid_surrogates_preserve_parent(self):
        for text in ("a\ud800", "a\udfff", "\ud800x", "\ud800\ud800",
                     "x" * 259 + "\ud800y", "x" * 259 + "\udfffy"):
            with self.subTest(text=text):
                self.check_event(parent=PARENT, image=name(text), exact=True,
                                 flags=HAS_PARENT)

    def test_discarded_suffix_is_ignored(self):
        prefix = "z" * 260
        self.check_event(image=name(prefix + "\udfff"), flags=TRUNCATED,
                         retained=prefix)


if __name__ == "__main__":
    unittest.main(verbosity=2)
