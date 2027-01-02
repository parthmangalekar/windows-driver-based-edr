# Changelog

## 2026-12-21 — Phase 3.3 · Read-only KMDF telemetry

- Added an exclusive read-only control endpoint, bounded polling, protocol discovery and statistics. Documented lifecycle, security and reconnect behavior.
- All 45 host tests passed. Both unsigned x64 builds and MSVC analysis finished without warnings or errors. Live device behavior remains unverified.

## 2026-12-21 — Phase 3.2 · Bounded event queue

- Added a 1,024-record nonpaged FIFO, saturating statistics, startup rollback and aggregate shutdown diagnostics.
- Both unsigned x64 rebuilds passed without warnings or errors. All 40 host tests passed. Kernel checks remain pending Phase 3.7.

## 2026-12-21 — Phase 3.1 · Shared event protocol

- Moved the unchanged 552-byte process event layout into a shared Windows header and defined a 32-byte versioned telemetry batch header. Added size, alignment and offset checks.
- Documented framing and counter semantics. Added user-mode C and C++ tests for malformed batches, arithmetic overflow and UTF-16 boundaries.
- All 33 tests passed. Unsigned Debug and Release x64 rebuilds completed with zero warnings or errors. No live driver tests ran in this phase.

## 2026-12-21 — Phase 2.4 · Test driver preparation

- Documented separate Debug output, test signing, symbol checks and deployment hashes. Preserved existing unsigned builds.
- Rebuilt Debug x64 without warnings or errors. All 25 synthetic tests passed. Verified matching symbols, image integrity flag, embedded signature and digest.
- Host trust checks rejected the self-signed chain as expected. Guest acceptance and runtime behavior remain unverified.

## 2026-12-21 — Phase 2.4 · Isolated runtime verification readiness

- Added host and guest prerequisites, expected diagnostics, seven manual runtime cases and recovery criteria.
- Checked the project, host tools, existing images and VM inventory. Both images remain unsigned. Network isolation and debugger readiness remain open. No live tests ran.

## 2026-12-20 — Phase 2.3 · Process callback integration

- Enabled image integrity checks and connected observation-only process notifications to the existing event constructor. Added precise observation timestamps and aggregate unload diagnostics.
- Propagated startup failures and paired successful registration with synchronous removal during KMDF unload.
- Passed 18 constructor tests and seven user-mode simulations. Debug and Release x64 rebuilds and MSVC driver analysis passed with zero warnings, errors or reported defects. Verified the integrity flag and notification and clock imports. Images remain unsigned and kernel execution is unverified.

## 2026-12-20 — Phase 2.2 · Process event construction and validation

- Added allocation-free creation and termination event construction with deterministic initialization and unchanged version 1 layout.
- Bounded UTF-16 image copies, preserved complete surrogate pairs at truncation and omitted malformed image metadata.
- Passed 18 synthetic tests against the C constructor in user mode. Unsigned Debug and Release x64 rebuilds passed with zero warnings or errors. Kernel runtime behavior remains unverified.

## 2026-12-20 — Phase 2.1 · Process monitoring architecture and event definitions

- Documented the planned process notification lifecycle, registration failures, concurrent access and cleanup.
- Defined version 1 creation and termination events with optional parent and image metadata. Added compile-time checks for field offsets, capacity, alignment and size.
- Rebuilt unsigned Debug and Release x64 with zero warnings or errors. Both native images import KMDF and neither imports process notification registration. No callbacks were registered and no driver was loaded.

## 2026-12-19 — Phase 1 · Development records

- Added a project handoff and changelog. Updated contributor guidance to require a review at the start of each session and updates before closing it.
- Checked the initial history against the setup commit, driver source, build records and lifecycle guide.

## 2026-12-19 — Phase 1 · KMDF driver lifecycle

- Added a minimal non-PnP driver with KMDF initialization, error reporting, lifecycle logging and an unload callback.
- Added a Visual Studio solution, a PowerShell build script and a guide to building the driver and managing its lifecycle.
- Fixed missing kernel headers by checking the alternate registered Windows Kits location for WDK build files.
- Debug and Release x64 builds passed with zero warnings or errors. Binary inspection confirmed the x64 native format and KMDF imports.
- The build script passed syntax validation. Direct script execution and driver runtime behavior remain unverified.

## 2026-12-19 — Phase 0 · Project setup

- Created the repository structure, ignore rules, architecture overview and development conventions.
- Verified the matching SDK and WDK with Visual Studio 2026. MSBuild resolved the x64 driver toolset, and MSVC parsed the kernel and KMDF headers with warnings treated as errors.
