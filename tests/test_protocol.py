"""Independent little-endian fixtures for both Windows user-mode readers."""

import ctypes as ct
from pathlib import Path
import shutil
import struct
import subprocess
import unittest


TESTS = Path(__file__).resolve().parent
MAX64 = (1 << 64) - 1


def event(kind=1, version=1, flags=0, parent=0, image=b"", length=None):
    if length is None:
        length = len(image)
    return struct.pack("<HHHHQQq520s", version, kind, flags, length,
                       MAX64, parent, -1, image)


def batch(*records, version=1, size=32, stride=552, count=None):
    if count is None:
        count = len(records)
    return struct.pack("<HHIQQQ", version, size, stride, count, MAX64, 42) + b"".join(records)


class ProtocolTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if ct.sizeof(ct.c_void_p) != 8 or not shutil.which("cl.exe"):
            raise RuntimeError("Use 64-bit Python in x64 Developer PowerShell with MSVC")
        build = TESTS / "build"
        build.mkdir(exist_ok=True)
        cls.readers = {}
        for language, mode in (("C", "/TC"), ("Cpp", "/TP")):
            dll = f"Protocol{language}.dll"
            subprocess.run([
                "cl.exe", "/nologo", "/W4", "/WX", "/O2", "/LD", mode,
                str(TESTS / "ProtocolHarness.c"), "/link", "/MACHINE:X64", f"/OUT:{dll}",
            ], check=True, cwd=build)
            reader = ct.CDLL(str(build / dll)).ValidBatch
            reader.argtypes = [ct.c_void_p, ct.c_size_t]
            reader.restype = ct.c_int
            cls.readers[language] = reader

    def check(self, data, valid=False):
        # Deliberately misalign the input to exercise the reader's local copies.
        storage = ct.create_string_buffer(b"!" + data)
        for language, reader in self.readers.items():
            with self.subTest(language=language, length=len(data)):
                self.assertEqual(reader(ct.byref(storage, 1), len(data)), valid)

    def test_valid_batches(self):
        self.check(batch(), True)
        self.check(batch(event(flags=5, parent=7, image="a\0b".encode("utf-16-le")),
                         event(kind=2)), True)

    def test_versions(self):
        for version in (0, 2, 65535):
            self.check(batch(event(), version=version))
            self.check(batch(event(), event(version=version)))

    def test_sizes(self):
        for size in (0, 31, 33, 65535):
            self.check(batch(event(), size=size))
        for stride in (0, 551, 553, 0xffffffff):
            self.check(batch(event(), stride=stride))

    def test_truncation_and_trailing_bytes(self):
        data = batch(event(), event(kind=2))
        for cut in (0, 1, 31, 32, 33, 583, 584, len(data) - 1):
            self.check(data[:cut])
        self.check(data + b"\0")

    def test_counts(self):
        self.check(batch(count=1))
        self.check(batch(event(), count=0))
        self.check(batch(event(), count=2))

    def test_size_overflow(self):
        for bits in (32, 64):
            # Multiplication wraps to zero or one record in unchecked arithmetic.
            period = (1 << bits) // 8  # gcd(552, 2**bits) == 8
            self.check(batch(count=period))
            self.check(batch(event(), count=period + 1))
            # Count that makes the header addition wrap to exactly zero.
            count = (-4 * pow(69, -1, period)) % period
            self.assertEqual((32 + count * 552) % (1 << bits), 0)
            self.check(batch(count=count))
        self.check(batch(count=MAX64))

    def test_utf16_boundaries(self):
        prefix = b"x\0" * 258
        pair = "\U0001f600".encode("utf-16-le")
        self.check(batch(event(image=prefix + pair, flags=4)), True)
        self.check(batch(event(image=prefix + b"x\0", flags=2)), True)
        for length in (1, 519, 521, 522, 65535):
            self.check(batch(event(length=length)))
        for image in (prefix + b"x\0" + pair[:2], pair[2:], pair[:2] + b"x\0"):
            self.check(batch(event(image=image)))
        self.check(batch(event(image=b"x\0", length=0)))

    def test_metadata(self):
        for record in (event(kind=3), event(flags=8), event(parent=1), event(flags=1),
                       event(flags=4), event(flags=6, image=b"x\0"),
                       event(kind=2, image=b"x\0"), event(kind=2, flags=1, parent=1)):
            self.check(batch(record))
