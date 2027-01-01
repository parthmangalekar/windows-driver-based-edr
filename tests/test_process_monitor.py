"""Simulate the driver's lifecycle without linking or invoking kernel APIs."""

import subprocess
import unittest

from wdk_build import build_harness


class ProcessMonitorTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        build = build_harness("ProcessMonitorHarness.c")
        cls.exe = build / "ProcessMonitorHarness.exe"

    def simulate(self, scenario):
        result = subprocess.run([self.exe, scenario], timeout=10)
        self.assertEqual(result.returncode, 0,
                         f"{scenario} failed at harness line {result.returncode}")

    def test_framework_failure(self):
        self.simulate("framework")

    def test_control_failure(self):
        self.simulate("control")

    def test_queue_allocation_failure(self):
        self.simulate("allocation")

    def test_registration_denied(self):
        self.simulate("denied")

    def test_registration_limit(self):
        self.simulate("slots")

    def test_duplicate_start_and_stop(self):
        self.simulate("pairing")

    def test_removal_failure(self):
        self.simulate("removal")

    def test_delivery_during_registration_and_removal(self):
        self.simulate("transition")

    def test_callback_mapping_and_counts(self):
        self.simulate("events")


if __name__ == "__main__":
    unittest.main(verbosity=2)
