# Windows Driver-Based EDR

An experimental endpoint detection and response (EDR) project for defensive research on Windows 11 x64.

**Phase 2.2 · Process event construction and validation.** The driver project includes a process event constructor tested with synthetic inputs in user mode. DriverEntry still only initializes KMDF and logs lifecycle events. There is no process callback registration, event collection, device interface, service or kernel runtime verification yet.

## Process monitoring roadmap

The [Phase 2 design](docs/phase-2.md) covers notification lifetime, event construction and ownership. Two proposed milestones remain.

- **2.3** Integrate observation-only notifications, registration failure handling and synchronized teardown.
- **2.4** Verify process churn, failure paths and unload in a separately authorized disposable VM. Record the results before starting kernel-to-user communication.

## Build the driver

From the repository root in PowerShell, run the following to build both unsigned configurations.

```powershell
.\scripts\build-driver.ps1
```

Alternatively, open `driver/Edr.sln` in Visual Studio 2026, select x64 and use **Build Solution**. See the [Phase 1 guide](docs/phase-1.md) for direct MSBuild commands, output paths and lifecycle details.

## Test process event construction

From the repository root in x64 Developer PowerShell with 64-bit Python 3 and MSVC, run

```powershell
python tests/test_process_event.py
```

The suite compiles the driver's ProcessEvent.c into a user-mode DLL under tests/build/ and checks synthetic events without installing or loading the driver. It uses only the Python standard library and the Windows build tools.

## Research objectives

- Measure the cost and reliability of collecting endpoint events under load.
- Evaluate detection rules against repeatable, synthetic event sequences.
- Make alerts explainable by retaining the rule identifier and the supporting event references.

## Planned architecture

The C driver will collect selected system events and pass them to a Rust service through a versioned interface. The service will validate and normalize each record before applying detection rules in user mode. Python tests will replay synthetic records so detection logic can be evaluated without a running driver.

| Directory | Planned responsibility |
| --- | --- |
| `driver/` | Kernel-mode C sources, driver project and packaging inputs |
| `service/` | Rust Windows service, event ingestion and alert output |
| `detection/` | Detection rules and their expected behavior |
| `tests/` | Python tests, synthetic fixtures and replay scenarios |
| `docs/` | Design decisions, event formats and lab procedures |
| `scripts/` | Repeatable setup checks and build automation |

The first interface design should define record sizes, version handling, access controls and how the service observes dropped events. Collection must remain bounded when the service is slow or unavailable. Automated response actions are outside the initial scope.

## Development environment

Use Visual Studio Community 2026 with the x64 MSVC tools, Spectre-mitigated libraries, MSBuild and WDK integration. The selected Windows SDK and WDK release is **10.0.28000.3231**. Its MSBuild target platform version is `10.0.28000.0`. See Microsoft's [WDK compatibility table](https://learn.microsoft.com/windows-hardware/drivers/other-wdk-downloads).

The planned service requires Rust and Cargo for `x86_64-pc-windows-msvc`. The test harness requires 64-bit Python 3. From an x64 Developer PowerShell session, check tool availability with the following commands.

```powershell
Get-Command cl.exe, link.exe, MSBuild.exe
MSBuild.exe -version -nologo
rustc -vV
cargo --version
python --version
```

Keep future kernel testing in an isolated, disposable Windows VM. Use synthetic data in shared fixtures and keep machine-specific traces, crash dumps and signing keys out of source control.
