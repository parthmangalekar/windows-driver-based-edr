"""Simulate the driver's lifecycle without linking or invoking kernel APIs."""

import os
from pathlib import Path
import shutil
import subprocess
import unittest


TESTS = Path(__file__).resolve().parent
KIT = "10.0.28000.0"


class ProcessMonitorTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not shutil.which("cl.exe") or os.getenv("VSCMD_ARG_TGT_ARCH") != "x64":
            raise RuntimeError("Use x64 Developer PowerShell with MSVC")
        import winreg
        key = r"SOFTWARE\Microsoft\Windows Kits\Installed Roots"
        for view in (winreg.KEY_WOW64_32KEY, winreg.KEY_WOW64_64KEY):
            try:
                with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, key, 0,
                                    winreg.KEY_READ | view) as kits:
                    root = Path(winreg.QueryValueEx(kits, "KitsRoot10")[0]) / "Include"
            except FileNotFoundError:
                continue
            km = root / KIT / "km"
            wdf = root / "wdf" / "kmdf" / "1.33"
            if (km / "ntddk.h").exists() and (wdf / "wdf.h").exists():
                break
        else:
            raise RuntimeError(f"Missing WDK headers for {KIT} and KMDF 1.33")
        build = TESTS / "build"
        build.mkdir(exist_ok=True)
        cls.exe = build / "ProcessMonitorHarness.exe"
        subprocess.run([
            "cl.exe", "/nologo", "/W4", "/WX", "/O2", "/D_AMD64_", "/DDBG=0",
            "/I", str(km), "/I", str(wdf), "/FIwarning.h",
            str(TESTS / "ProcessMonitorHarness.c"), "/link", "/MACHINE:X64",
        ], cwd=build, check=True)

    def simulate(self, scenario):
        result = subprocess.run([self.exe, scenario], timeout=10)
        self.assertEqual(result.returncode, 0,
                         f"{scenario} failed at harness line {result.returncode}")

    def test_framework_failure(self):
        self.simulate("framework")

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
