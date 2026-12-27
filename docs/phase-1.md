# Phase 1 · KMDF driver lifecycle

The target is Windows 11 x64. The solution produces an unsigned kernel binary for build verification only. There is no INF, certificate, deployment step or live test.

## Build from the repository root

Use Visual Studio 2026 with C++ x64 tools, Spectre-mitigated libraries, WDK integration and the matching SDK and WDK 10.0.28000.3231. The project selects kit directory `10.0.28000.0` and KMDF 1.33. The installed WDK uses the `Windows10` MSBuild family name for Windows 11 targets. This project does not enforce an OS version at runtime.

The script uses Visual Studio Installer's `vswhere.exe` to locate x64 MSBuild. It defaults to both configurations and stops on failure. To select a single build, use either command below.

```powershell
.\scripts\build-driver.ps1 -Configuration Debug
.\scripts\build-driver.ps1 -Configuration Release
```

If local script execution is restricted, run these commands in x64 Developer PowerShell without changing policy.

```powershell
MSBuild.exe .\driver\Edr.sln /t:Rebuild /p:Configuration=Debug /p:Platform=x64 /p:SignMode=Off
MSBuild.exe .\driver\Edr.sln /t:Rebuild /p:Configuration=Release /p:Platform=x64 /p:SignMode=Off
```

| Configuration | Compiler options | Output |
| --- | --- | --- |
| Debug | `/W4 /WX /Od` | `driver/build/x64/Debug/Edr.sys` |
| Release | `/W4 /WX /O2` | `driver/build/x64/Release/Edr.sys` |

Both builds treat compiler warnings as errors. The project checks the alternate registered Windows Kits root for the selected WDK build files because the native registry view may point to an incomplete kit. If the driver targets are missing, the build fails before compilation.

## Lifecycle and ownership

This section describes the original Phase 1 baseline. See the [current process monitor lifecycle](phase-2.md#start-rollback-and-unload) for registration after framework startup and removal during unload.

1. Windows calls `DriverEntry` at `PASSIVE_LEVEL`. The driver passes the system-owned driver object and registry path to KMDF without retaining pointers. It never reads or monitors registry values.
2. `WDF_DRIVER_CONFIG_INIT` initializes a stack-local configuration. This software-only driver has no hardware to enumerate, so it uses `WdfDriverInitNonPnpDriver`, omits the device-add callback and registers `EdrEvtDriverUnload`.
3. [WdfDriverCreate](https://learn.microsoft.com/windows-hardware/drivers/ddi/wdfdriver/nf-wdfdriver-wdfdrivercreate) creates the framework driver object. On failure, the driver logs the hexadecimal status and returns it immediately. No driver-owned allocations need rollback. On success it logs initialization and returns the framework status.
4. During normal unload, KMDF calls [EdrEvtDriverUnload](https://learn.microsoft.com/windows-hardware/drivers/ddi/wdfdriver/nc-wdfdriver-evt_wdf_driver_unload) at `PASSIVE_LEVEL`. The callback logs the start of unloading. KMDF owns and tears down the driver object. There are no devices, workers, buffers or external registrations to release. Future resources will need explicit failure and unload paths.

[Non-PnP KMDF guidance](https://learn.microsoft.com/windows-hardware/drivers/wdf/using-kernel-mode-driver-framework-with-non-pnp-drivers) governs the callback configuration. No control device or I/O endpoint is exposed. `DbgPrintEx` uses fixed strings and the IHV driver component. Initialization and unloading use information level, failures use error level. Debugger filtering determines visibility.

## Verification boundary

A successful build checks compilation and linking. Inspecting the PE headers and imports confirms the x64 native image and KMDF loader dependency. These checks cannot confirm successful initialization, log visibility or teardown. Reserve runtime validation for a separately authorized disposable VM. No live driver operation belongs in the build script.
