"""Run the production queue with simulated pool and lock primitives."""
from concurrent.futures import ThreadPoolExecutor
import ctypes as ct
import struct
import threading
import unittest

from wdk_build import build_harness


class Stats(ct.Structure):
    _fields_ = [(k, ct.c_uint64) for k in
                "produced enqueued dequeued dropped discarded creates exits".split()] + [
                    ("depth", ct.c_uint32), ("capacity", ct.c_uint32), ("peak", ct.c_uint32)]


def record(i):
    return struct.pack("<HHHHQQq", 1, 1, 0, 520, i, 0, i) + struct.pack("<H", i % 50000) * 260


class QueueTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        exports = ("Initialize", "Enqueue", "Dequeue", "Snapshot", "Shutdown", "Cleanup")
        build = build_harness("QueueHarness.c", *("/EXPORT:EdrQueue" + f for f in exports))
        cls.q = ct.CDLL(str(build / "QueueHarness.dll"))
        cls.q.EdrQueueEnqueue.argtypes = [ct.c_void_p]
        cls.q.EdrQueueEnqueue.restype = ct.c_ubyte
        cls.q.EdrQueueDequeue.argtypes = [ct.c_void_p, ct.c_uint32]
        cls.q.EdrQueueSnapshot.argtypes = [ct.POINTER(Stats)]
        for f in ("Snapshot", "Shutdown", "Cleanup"):
            getattr(cls.q, "EdrQueue" + f).restype = None

    def setUp(self):
        self.assertEqual(self.q.EdrQueueInitialize(), 0)

    def tearDown(self):
        self.q.EdrQueueCleanup()
        self.assertEqual(self.q.Outstanding(), 0)

    def stats(self, saturated=False):
        s = Stats()
        self.q.EdrQueueSnapshot(ct.byref(s))
        self.assertLessEqual(s.depth, s.peak)
        self.assertLessEqual(s.peak, s.capacity)
        self.assertEqual(s.capacity, 1024)
        if not saturated:
            self.assertEqual(s.produced, s.enqueued + s.dropped)
            self.assertEqual(s.produced, s.creates + s.exits)
            self.assertEqual(s.enqueued, s.dequeued + s.depth + s.discarded)
        return s

    def take(self, count):
        out = ct.create_string_buffer(count * 552 + 8)
        n = self.q.EdrQueueDequeue(out, count)
        self.assertTrue(0 <= n <= count)
        self.assertEqual(out.raw[n*552:], bytes(len(out) - n*552))
        return [out.raw[i*552:(i+1)*552] for i in range(n)]

    def test_empty_single_owned_copy(self):
        self.assertFalse(self.take(64))
        src = ct.create_string_buffer(record(17))
        self.assertTrue(self.q.EdrQueueEnqueue(src))
        src.raw = bytes(len(src))
        self.assertFalse(self.take(0))
        self.assertEqual(self.take(4), [record(17)])
        self.assertEqual(self.stats().depth, 0)

    def test_full_drop_newest(self):
        for i in range(1031):
            self.assertEqual(self.q.EdrQueueEnqueue(record(i)), i < 1024)
        self.assertEqual(self.stats().dropped, 7)
        self.assertEqual(self.take(1024), [record(i) for i in range(1024)])
        self.assertEqual(self.stats().peak, 1024)

    def test_partial_wraparound(self):
        for base in range(0, 6000, 300):
            for i in range(base, base + 300):
                self.assertTrue(self.q.EdrQueueEnqueue(record(i)))
            self.assertEqual(self.take(37), [record(i) for i in range(base, base + 37)])
            self.assertEqual(self.take(300), [record(i) for i in range(base+37, base+300)])
        self.assertEqual(self.stats().dequeued, 6000)

    def test_saturation(self):
        self.q.SeedCounters()
        for i in range(1026):
            self.q.EdrQueueEnqueue(record(i))
        self.take(2)
        s = self.stats(True)
        for n in (s.produced, s.enqueued, s.dequeued, s.dropped, s.creates):
            self.assertEqual(n, 2**64-1)

    def test_lifetime_and_failure(self):
        self.assertNotEqual(self.q.EdrQueueInitialize(), 0)
        for _ in range(5):
            self.q.EdrQueueEnqueue(record(1))
            self.q.EdrQueueShutdown()
            self.q.EdrQueueShutdown()
            self.assertFalse(self.q.EdrQueueEnqueue(record(2)))
            self.assertFalse(self.take(1))
            self.assertEqual(self.stats().discarded, 1)
            self.q.EdrQueueCleanup()
            self.q.EdrQueueCleanup()
            self.assertEqual(self.q.Outstanding(), 0)
            self.q.SetAllocationFailure(1)
            self.assertNotEqual(self.q.EdrQueueInitialize(), 0)
            self.q.SetAllocationFailure(0)
            self.assertEqual(self.q.EdrQueueInitialize(), 0)
            self.assertEqual(self.stats().produced, 0)

    def test_concurrent_producers_and_consumer(self):
        gate = threading.Barrier(5, timeout=10)

        def produce(k):
            gate.wait()
            return [i for i in range(k, 8000, 4) if self.q.EdrQueueEnqueue(record(i))]

        received = [[] for _ in range(4)]
        with ThreadPoolExecutor(4) as pool:
            jobs = [pool.submit(produce, k) for k in range(4)]
            gate.wait()
            while not all(j.done() for j in jobs) or self.stats().depth:
                for data in self.take(64):
                    i = struct.unpack_from("<Q", data, 8)[0]
                    self.assertEqual(data, record(i))
                    received[i % 4].append(i)
            self.assertEqual(received, [j.result() for j in jobs])
        self.assertEqual(self.stats().produced, 8000)
