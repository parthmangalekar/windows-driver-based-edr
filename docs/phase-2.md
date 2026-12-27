# Phase 2 · Process monitoring

Phase 2.3 connects [DriverEntry and unload](../driver/Driver.c) to the
[process monitor](../driver/ProcessMonitor.c). The implementation builds
and counts events. Only aggregate counts survive the callback. Verification
so far covers unsigned builds, static analysis and user-mode simulations.

## Notification source

Use [PsSetCreateProcessNotifyRoutineEx](https://learn.microsoft.com/windows-hardware/drivers/ddi/ntddk/nf-ntddk-pssetcreateprocessnotifyroutineex)
with one [process notification routine](https://learn.microsoft.com/windows-hardware/drivers/ddi/ntddk/nc-ntddk-pcreate_process_notify_routine_ex).
Observe only. Never change CreationStatus. A creation notification describes
an attempt and does not guarantee the process will run. Processes already
running at registration may produce only a termination event.

| Callback input | Event | Metadata |
| --- | --- | --- |
| CreateInfo present | Creation | ProcessId, optional ParentProcessId and ImageFileName |
| CreateInfo absent | Termination | ProcessId only, with no parent or image lookup |

Use the supplied ProcessId on both paths. The current thread may belong to
the creator. The parent in [PS_CREATE_NOTIFY_INFO](https://learn.microsoft.com/windows-hardware/drivers/ddi/ntddk/ns-ntddk-_ps_create_notify_info)
can differ from the creator. Capture the observation time on entry using
[KeQuerySystemTimePrecise](https://learn.microsoft.com/windows-hardware/drivers/ddi/wdm/nf-wdm-kequerysystemtimeprecise).
System time can move backwards and Windows can reuse PIDs. Neither field
alone identifies a process instance.

## Image integrity

Both configurations link with [/INTEGRITYCHECK](https://learn.microsoft.com/cpp/build/reference/integritycheck-require-signature-check).
This sets IMAGE_DLLCHARACTERISTICS_FORCE_INTEGRITY (0x0080). The build
keeps SignMode off. The flag requests signature verification and supplies
no signature. The unsigned outputs are for build inspection only.

Use dumpbin /headers on each Edr.sys to check for "Check integrity" and
/imports to check for PsSetCreateProcessNotifyRoutineEx, KeQuerySystemTimePrecise
and KMDF binding. Add /p:RunCodeAnalysis=true /p:EnableMicrosoftCodeAnalysis=true
to the [rebuild commands](phase-1.md) for MSVC driver analysis.

## Start, rollback and unload

1. DriverEntry and EdrEvtDriverUnload serialize start and stop at PASSIVE_LEVEL.
   They alone access the registration flag. A failed WdfDriverCreate returns
   its status before any registration attempt.
2. Start rejects duplicate ownership and initializes both counters before
   calling PsSetCreateProcessNotifyRoutineEx with Remove set to FALSE. A
   notification can arrive before registration returns. Registration is the
   last fallible startup operation. Success records ownership.
3. On registration failure, DriverEntry logs and propagates the original
   status. KMDF owns its driver object. No driver allocation or registration
   needs rollback. STATUS_INVALID_PARAMETER may indicate a duplicate or
   exhausted slots. STATUS_ACCESS_DENIED may indicate missing image integrity.
4. Stop skips removal without ownership. Otherwise it passes the same routine
   with Remove set to TRUE outside the callback, holding no lock. Successful
   removal waits for active invocations. Only then does stop clear ownership
   and log final creation and termination totals.

An unexpected removal failure preserves the ownership flag and suppresses
the success summary. Unload logs the error and asserts in Debug. KMDF's void
unload callback cannot cancel unloading. If the callback remained registered,
returning would be unsafe. Treat this as a release blocker if observed.
There is no supported recovery in this unload path.

## Concurrent callbacks and data ownership

Callbacks run at PASSIVE_LEVEL in a critical region with normal kernel APCs
disabled. Expect concurrent invocations. Avoid waits, file I/O, per-event
pool allocations and unbounded work. Build each zero-initialized event in
private storage. All callback arguments and nested buffers are borrowed
only until return. Copy scalar values and bounded image bytes immediately.
Never retain object pointers, string descriptors or handles.

Each invocation uses one stack-local event. After a successful build it
increments one aligned 64-bit counter with InterlockedIncrement64 and
discards the event. There is no queue, worker or consumer to stop separately.
Callbacks can finish during removal. The OS removal wait protects their
lifetime and makes the final counts stable. There is no per-event logging.
Debugger output uses the IHV driver component, information level for start
and totals, and error level for failures. Counts reflect notifications,
including creation attempts, and need not match.

## Internal event version 1

[ProcessEvent.h](../driver/ProcessEvent.h) defines a driver-only value with
natural x64 alignment of 8 bytes and a size of 552 bytes. Compile-time checks
cover every offset, alignment and total size. Increment the internal version
when layout or meaning changes. Reject unknown versions, types and flag bits
before interpreting the remaining fields. Never export the raw structure.

| Offset | Field | Type | Meaning |
| ---: | --- | --- | --- |
| 0 | Version | UINT16 | 1 |
| 2 | Type | UINT16 | 1 creation, 2 termination |
| 4 | Flags | UINT16 | 1 parent present, 2 image truncated locally, 4 exact image name |
| 6 | ImageLengthBytes | UINT16 | Even byte count from 0 through 520 |
| 8 | ProcessId | UINT64 | Numeric PID converted through ULONG_PTR |
| 16 | ParentProcessId | UINT64 | Same conversion, zero when absent |
| 24 | TimestampUtc100ns | INT64 | 100 ns intervals since 1601-01-01 UTC |
| 32 | ImageName | WCHAR[260] | Counted UTF-16 code units, unused bytes zero |

Set the parent flag only for a supplied parent ID. Termination leaves flags,
parent, image length and image storage zero. Treat a missing image descriptor,
null buffer, empty or odd byte length, or Length exceeding MaximumLength as
absent. Leave both image flags clear in that case.

For a valid image, copy at most 520 bytes from the counted source. This is
a storage budget, independent of Windows path limits. When shortening, omit
a trailing high surrogate at the cut and set the truncation flag. Record the
actual bytes copied. Set the exact flag only if FileOpenNameAvailable is true
and the complete name fits. Otherwise the source may itself be partial.
Treat the name as untrusted data and never scan past the count for a null.

## Constructing an event

Call [EdrBuildProcessEvent](../driver/ProcessEvent.c) at PASSIVE_LEVEL with
exclusive writable output. The descriptor and aligned input buffer must be
stable, readable kernel memory independent of that output for the entire
call. Descriptor checks cannot establish pointer validity.

The constructor clears all 552 bytes before checking the type. Null output
or an unknown type returns FALSE. A valid type returns TRUE even if optional
metadata is absent. Supply the PID and observation timestamp by value.
Pass zero for an unknown parent. Termination ignores all creation metadata.
No allocation, clock read or shared state is required.

An unpaired surrogate in the inspected prefix discards the whole image and
preserves the other fields. Validation reads at most 260 UTF-16 units plus
one lookahead when a high surrogate lands at the boundary. A valid pair
that straddles the cut is omitted in full. The discarded suffix beyond this
check is never scanned. Embedded nulls count towards the source length.

## Verification

The [constructor suite](../tests/test_process_event.py) compiles the same C file
with SDK declarations in place of kernel headers. It compares the full
event against expected bytes and checks guards around the output. See the
[test command](../README.md#test-process-monitoring).

The [lifecycle tests](../tests/test_process_monitor.py) run the driver sources
in a [user-mode harness](../tests/ProcessMonitorHarness.c) with WDK types.
It substitutes framework initialization, registration, time and logging.
It calls the actual callback synchronously at selected points, including
inside simulated registration and removal. This checks ordering, argument
mapping, status propagation and diagnostic counts. It cannot reproduce kernel
scheduling, real rundown waits or debugger visibility. The harness uses
DBG=0 so the removal failure test can inspect the error path without trapping.

Reserve signature acceptance, actual delivery, debugger visibility, concurrent
process churn and unload with callbacks in flight for a separately authorized
disposable VM with an appropriately signed image.
