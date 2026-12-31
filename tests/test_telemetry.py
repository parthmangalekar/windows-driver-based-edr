"""In-place METHOD_BUFFERED simulations against the production request handler."""
import ctypes as ct
import struct
import unittest

from test_queue import record
from wdk_build import build_harness

INFO, READ, STATS = 0x80006000, 0x80006004, 0x80006008


def request(limit=0, version=1, size=8):
    return struct.pack("<HHI", version, size, limit)


class TelemetryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        build = build_harness("TelemetryHarness.c", "/EXPORT:EdrTelemetry",
                              "/EXPORT:EdrQueueInitialize", "/EXPORT:EdrQueueCleanup",
                              "/EXPORT:EdrQueueEnqueue")
        cls.lib = ct.CDLL(str(build / "TelemetryHarness.dll"))
        cls.lib.EdrTelemetry.argtypes = [ct.c_uint32, ct.c_void_p, ct.c_size_t,
                                         ct.c_void_p, ct.c_size_t, ct.POINTER(ct.c_size_t)]
        cls.lib.EdrQueueEnqueue.argtypes = [ct.c_void_p]
        cls.lib.SetSequence.argtypes = [ct.c_uint64]

    def setUp(self):
        self.assertEqual(self.lib.EdrQueueInitialize(), 0)
        self.lib.SetSequence(0)

    def tearDown(self):
        self.lib.EdrQueueCleanup()

    def call(self, code, req, size, valid=True):
        buf = ct.create_string_buffer(b"\xa5" * (max(size, len(req)) + 8))
        buf[:len(req)] = req
        original = buf.raw
        n = ct.c_size_t(999)
        rc = self.lib.EdrTelemetry(code, buf, len(req), buf, size, ct.byref(n))
        self.assertEqual(rc == 0, valid)
        self.assertLessEqual(n.value, size if valid else 0)
        self.assertEqual(buf.raw[n.value:], original[n.value:])
        return buf.raw[:n.value]

    def test_info_stats(self):
        self.assertEqual(self.call(INFO, request(), 24),
                         struct.pack("<HHIIIII", 1, 24, 32, 552, 64, 80, 1024))
        for i in range(1027):
            self.lib.EdrQueueEnqueue(record(i))
        self.call(READ, request(2), 1136)
        self.assertEqual(self.call(STATS, request(), 80), struct.pack(
            "<HHIII8Q", 1, 80, 1024, 1022, 1024, 1027, 1024, 2, 3, 0, 1027, 0, 1))

    def test_malformed_does_not_consume(self):
        self.lib.EdrQueueEnqueue(record(42))
        for req in (b"", request(1)[:-1], request(1)+b"x", request(1, 2),
                    request(1, size=7), request(), request(65), request(0xffffffff)):
            self.call(READ, req, 35360, False)
        for size in (0, 31, 32, 583, 584, 35359):
            self.call(READ, request(64), size, False)
        for op, length in ((INFO, 24), (STATS, 80)):
            self.call(op, request(), length-1, False)
            self.call(op, request(1), length, False)
        self.call(0x80002004, request(1), 584, False)
        self.call(READ+3, request(1), 584, False)
        self.assertEqual(self.call(READ, request(1), 584),
                         struct.pack("<HHIQQQ", 1, 32, 552, 1, 0, 0)+record(42))

    def test_batch_limit_empty_and_reconnect(self):
        for i in range(65):
            self.lib.EdrQueueEnqueue(record(i))
        for seq, ids in enumerate((range(64), [64], [], [])):
            expected = struct.pack("<HHIQQQ", 1, 32, 552, len(ids), 0, seq)
            self.assertEqual(self.call(READ, request(64), 35360),
                             expected + b"".join(record(i) for i in ids))
            self.call(INFO, request(), 24)

    def test_sequence_exhaustion(self):
        self.lib.SetSequence(2**64-1)
        self.lib.EdrQueueEnqueue(record(9))
        self.call(READ, request(1), 584, False)
        self.assertEqual(struct.unpack_from("<I", self.call(STATS, request(), 80), 8)[0], 1)
