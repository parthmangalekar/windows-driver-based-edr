# Windows Driver-Based EDR

An experimental endpoint detection and response (EDR) project for defensive research on Windows 11 x64.

**Phase 0 · Environment and repository setup.** This repository contains the project plan and directory structure. There is no driver, service, build target, or test suite yet.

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

The planned service requires Rust and Cargo for `x86_64-pc-windows-msvc`. The test harness will require Python 3. From an x64 Developer PowerShell session, check tool availability with the following commands.

```powershell
Get-Command cl.exe, link.exe, MSBuild.exe
MSBuild.exe -version -nologo
rustc -vV
cargo --version
python --version
```

Keep future kernel testing in an isolated, disposable Windows VM. Use synthetic data in shared fixtures and keep machine-specific traces, crash dumps and signing keys out of source control.
