"""Build x64 simulations with the selected WDK headers."""
import os
from pathlib import Path
import shutil
import subprocess


TESTS = Path(__file__).resolve().parent
KIT = "10.0.28000.0"


def build_harness(source, *options):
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
    subprocess.run([
        "cl.exe", "/nologo", "/W4", "/WX", "/O2", *(["/LD"] if options else []), "/D_AMD64_", "/DDBG=0",
        "/I", str(km), "/I", str(wdf), "/FIwarning.h",
        str(TESTS / source), "/link", "/MACHINE:X64", *options,
    ], cwd=build, check=True)
    return build
