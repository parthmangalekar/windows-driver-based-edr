# Phase 2.4 — Isolated runtime verification

**Preparation only, 2026-12-21. Live testing is blocked.** Neither build has
run in the guest. All cases below are pending. Keep these manual checks out
of test discovery. Never use the host as the driver target.

## Initial host review before test signing

This inventory predates guest debugging setup. Recheck the current baseline
before testing. The [host preparation guide](phase-2-preparation.md) covers
the separate test-signed Debug copy. Original project builds remain unsigned.

- [x] Both solution configurations build x64. Edr.vcxproj selects the
  WindowsKernelModeDriver10.0 toolset, Desktop KMDF 1.33, Windows10 target,
  kit 10.0.28000.0, level 4 warnings as errors and /INTEGRITYCHECK.
  Debug disables optimization and Release uses MaxSpeed. The project and
  build script select SignMode=Off. The script defaults to both builds.
- [x] x64 Developer PowerShell found MSVC and Dumpbin 14.52.37032,
  MSBuild 18.13.2 and SignTool 10.0.28000.3231. SDK and WDK release
  10.0.28000.3231 is installed. WinDbg, KD and SymChk of that release
  are in the kit's Debuggers/x64 directory. Use full paths if needed.
- [x] Existing Debug and Release Edr.sys files under driver/build/x64
  have the integrity flag and report NotSigned. Both have adjacent PDBs.
  Prior builds and simulations are recorded in the [changelog](../CHANGELOG.md).
  No rebuild or symbol match was attempted here.
- [x] VirtualBox 7.2.24 reports a powered-off Windows 11 x64 VM with
  4650 MB, five CPUs, EFI and Secure Boot. VM metadata specifies TPM 2.0.
  The clean snapshot is current. Clipboard, drag and drop, remote display
  and UARTs are disabled. No shared folders or USB filters were listed.
  xHCI is enabled. NIC 1 has a connected NAT cable. Treat external access
  as possible. Snapshot presence alone does not verify recovery.

Repeat the inventory on the host with the installed VBoxManage executable.
Keep raw output private.

```powershell
VBoxManage --version
VBoxManage showvminfo EDR-Lab --machinereadable
VBoxManage snapshot EDR-Lab list --machinereadable
```

## Manual gates for a future authorized session

Stop at any unchecked gate before conducting driver tests.

### Host operator

- [ ] Obtain explicit scope for isolated setup, guest driver operations,
  evidence handling and rollback. Identify the disposable target by UUID.
  Preserve the clean snapshot. Verify recovery on a disposable copy before
  relying on it. Check free disk space for differencing disks and dumps.
- [ ] Arrange an approved offline lab or a dedicated debugger-only link
  without Internet, LAN or host service access. Recheck NICs, forwarding,
  mounted media, USB attachments, clipboard and shares after each restore.
  Use an approved one-way transfer such as read-only media.
- [ ] Obtain an approved signed x64 candidate for the existing guest
  policy, matching private PDB and source revision. Start with Debug.
  Keep keys outside the VM and repository. Review Microsoft's
  [driver signing policy](https://learn.microsoft.com/windows-hardware/drivers/install/kernel-mode-code-signing-policy--windows-vista-and-later-).
  Do not relax boot protections or trust a new certificate to get a pass.
- [ ] For a standalone embedded-signed image under standard policy, run the following from
  the candidate directory in x64 Developer PowerShell. Require successful
  [kernel signature verification](https://learn.microsoft.com/windows-hardware/drivers/devtest/signtool),
  native x64, Check integrity, expected KMDF binding, process notification
  and precise time imports, and matching symbols. Record the signed hash.
  Guest policy acceptance remains a separate check. For the isolated
  test-signing path, record the host trust failure separately, require
  independent signature and digest checks as described in the preparation
  guide and obtain explicit approval for the guest test policy before use.

```powershell
signtool.exe verify /kp /v .\Edr.sys
dumpbin.exe /headers /imports .\Edr.sys
& "${env:ProgramFiles(x86)}\Windows Kits\10\Debuggers\x64\symchk.exe" .\Edr.sys /s .
Get-FileHash .\Edr.sys -Algorithm SHA256
```

- [ ] Confirm an approved guest kernel debugging transport with the guest
  operator. Verify target identity in host WinDbg or KD with `vertarget`,
  kernel symbols with `lmvm nt`, and capture timestamps and output before
  startup. Confirm [debug message filtering](https://learn.microsoft.com/windows-hardware/drivers/debugger/reading-and-filtering-debugging-messages)
  passes IHVDRIVER INFO and ERROR (bits 3 and 0). Missing INFO makes
  lifecycle evidence inconclusive. Do not infer visibility from tool presence.

### Guest operator only

- [ ] Confirm local administrator access, a disposable account, synthetic
  data, no external route, working recovery access and a private dump
  destination. Check the installed OS build and KMDF 1.33 compatibility.
  Record Secure Boot, memory integrity and applicable code integrity
  policies. Compare with the approved baseline. Use read-only checks such as

```powershell
Get-CimInstance Win32_OperatingSystem | Select-Object Version,BuildNumber,OSArchitecture
Confirm-SecureBootUEFI
Get-CimInstance -Namespace root\Microsoft\Windows\DeviceGuard -ClassName Win32_DeviceGuard
Get-NetRoute -DestinationPrefix '0.0.0.0/0','::/0'
sc.exe query EdrLab
```

- [ ] Before provisioning, expect service error 1060 (absent). Stop on a
  name collision. Under a separate deployment approval, have the operator
  provision the reviewed non-PnP kernel service named EdrLab with demand
  start. Verify `sc.exe qc EdrLab`, the exact local image path, its SHA-256
  against the host record and STOPPED state. No existing installer is assumed.
  Keep a guest PowerShell console open throughout each test.

## Evidence and expected diagnostics

Use [Driver.c](../driver/Driver.c) and [ProcessMonitor.c](../driver/ProcessMonitor.c)
as the message contract. Capture only the current interval. The first two
lines below are INFO in order, once each per successful cycle. The last
three are alternative ERROR paths. Substitute decimal totals and eight hex
digits for the C format fields.

```text
Edr: process notifications registered
Edr: process notifications stopped, creates=%I64d exits=%I64d
Edr: WdfDriverCreate failed (0x%08X)
Edr: process registration failed (0x%08X)
Edr: process removal failed (0x%08X)
```

Framework failure precedes registration. Registration failure returns the
status without owning a callback. Neither startup error should produce a
success pair. A policy rejection may occur before DriverEntry with no Edr
line. Removal failure is a **release blocker**. Unload cannot veto it and
an assertion may fire. Never retry in that guest state.

The callback discards its local event. There is no per-PID output. Successful
removal drains callbacks before printing totals. Background activity,
including service commands, can add counts. Creates and exits need not
match. Lower bounds test aggregate behavior only. For direct attribution
on a separate Debug run, use matching host debugger symbols to observe
EdrProcessNotify for the recorded child PID, non-null CreateInfo on create
and null on exit, and the corresponding increment. Resume promptly.
Mark attribution unverified if unavailable. Avoid breaks during stress.

## Future manual cases

Only after all gates pass, use guest `sc.exe start EdrLab` and
`sc.exe stop EdrLab` for start and stop below. Check `sc.exe query EdrLab`
after each transition. Use a proposed 30-second limit per transition
excluding deliberate debugger pauses. On timeout stop issuing commands.
Host observes the debugger throughout and checks `lm m Edr` for presence
while running and absence after stop. Use fresh cycles for each case.

1. **Initialization.** Start from STOPPED. Require RUNNING, the registration
   line once, the correct module and symbols (`lmvm Edr`) and a responsive
   guest. Stop and require the normal unload checks in case 5.
2. **Creation.** Start, launch one held child using the guest snippet below,
   record its PID and confirm it remains alive. Stop while it is alive.
   Require creates >= 1. Let the child exit before continuing.
3. **Termination.** Launch a held child before starting. Confirm it is
   still alive after registration. Wait for its natural exit and check
   exit code zero before stopping. Require exits >= 1. A child that exited
   too soon invalidates this trial.

```powershell
$child = Start-Process "$env:SystemRoot\System32\ping.exe" -ArgumentList '-n 61 127.0.0.1' -PassThru -WindowStyle Hidden
$child.Id
$child.HasExited
# At the wait step only
$child.WaitForExit()
$child.ExitCode
```

4. **Concurrent activity.** Start and run the following guest workload.
   Record each PID and exit result privately. Require overlapping lifetimes,
   40 successful completions and after stop both counts >= 40. A launch
   failure or missing overlap invalidates the workload. A confirmed shortfall
   fails the case. Check responsiveness during and after each wave.

```powershell
1..5 | ForEach-Object {
    $wave = 1..8 | ForEach-Object {
        Start-Process "$env:SystemRoot\System32\ping.exe" -ArgumentList '-n 3 127.0.0.1' -PassThru -WindowStyle Hidden -ErrorAction Stop
    }
    if ($wave.HasExited -contains $true) { throw 'Overlap not confirmed' }
    foreach ($p in $wave) {
        if (!$p.WaitForExit(10000)) { throw 'Child timeout' }
        $p | Select-Object Id,ExitCode
    }
}
```

5. **Unload.** Check idle stop first. Repeat in a new cycle with the
   workload running in a second guest console. Stop during wave two and
   allow remaining waves to finish. Require STOPPED, one totals line,
   module absence and no further Edr output, crash or hang for 30 seconds.
   Do not apply the 40-event threshold across stop. Record whether activity
   overlapped stop. This cannot prove an in-flight callback at removal.
6. **Repeated lifecycle.** Complete ten consecutive start/work/stop cycles
   without reboot. Alternate idle and one full eight-child wave. Require
   ten ordered pairs, successful transitions, both totals >= 8 on active
   cycles and no stale module. Investigate accumulating totals. Confirm
   reset directly in a separate debugger run before registration if needed.
7. **Failure recovery.** Rehearse rollback on the disposable copy. For any
   actual startup failure collect service status, System and
   Microsoft-Windows-CodeIntegrity/Operational entries and debugger status.
   Require no running service or resident module after failed initialization.
   Never induce removal failure or a crash. Retain simulated failure coverage
   separately. On a hang, assertion, crash or removal error, halt testing,
   preserve approved evidence privately and have the host operator restore
   the disposable target under rollback approval. Verify clean boot, original
   policy, isolation and absent service/module. Recovery passes only after
   baseline restoration. The original failure stays open.

## Closeout

Record configuration, guest build, image hash, cycle, timestamps, workload,
states, diagnostics, counts, anomalies and verdict per case. Use **blocked**
for unmet gates, **inconclusive** for missing evidence, **fail** for a
violated expectation and **pass** only with observed support. Stop on any
unexpected error. Repeat independently for an approved Release candidate
after Debug passes. Restore the clean baseline at the end. Publish only
sanitized summaries. Keep raw traces, dumps and signing material private.
