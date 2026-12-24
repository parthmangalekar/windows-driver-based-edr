# Phase 2 · Process monitoring

Phase 2.2 implements event construction for the design below. The driver still
only initializes and unloads. It registers no notification routine.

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

## Start and stop

1. Serialize lifecycle operations at PASSIVE_LEVEL. After KMDF initialization,
   prepare all shared state and synchronization before registering. A callback
   can arrive immediately. Make registration the last fallible startup step.
2. Register once with Remove set to FALSE. Record ownership only on success.
   On failure, log the status without process data, release resources acquired
   by this attempt and propagate the failure. Never remove a registration
   this attempt did not acquire. STATUS_INVALID_PARAMETER can indicate a
   duplicate or exhausted slots. STATUS_ACCESS_DENIED can indicate a missing
   FORCE_INTEGRITY image flag. Check image integrity and signing prerequisites
   before live testing.
3. On unload or rollback after successful registration, mark the monitor
   stopping under its state lock. Release the lock before calling the same
   API with the same routine and Remove set to TRUE. Never remove from the
   callback. Successful removal waits for active invocations to return.
4. Only after removal succeeds, clear ownership, drain any deferred work and
   release shared storage. Removal failure is a lifecycle defect. KMDF unload
   cannot veto unloading, so a logged error or a retained allocation cannot
   protect the callback code. Verify exact registration pairing before deployment.

## Concurrent callbacks and data ownership

Callbacks run at PASSIVE_LEVEL in a critical region with normal kernel APCs
disabled. Expect concurrent invocations. Avoid waits, file I/O, per-event
pool allocations and unbounded work. Build each zero-initialized event in
private storage. All callback arguments and nested buffers are borrowed
only until return. Copy scalar values and bounded image bytes immediately.
Never retain object pointers, string descriptors or handles.

Keep borrowed memory access outside spin locks. Under a short lock, recheck
the stopping flag and transfer only a completed value into driver-owned
nonpaged storage if a consumer exists. Discard it on shutdown. If bounded
storage is exhausted, count the loss and return without waiting. No callback
may reference shared state after releasing its lifetime protection. Phase 2.2
uses caller-owned storage and defines no transport.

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

The [Python suite](../tests/test_process_event.py) compiles the same C file
with SDK declarations in place of kernel headers. It compares the full
event against expected bytes and checks guards around the output. See the
[test command](../README.md#test-process-event-construction).

Exercise registration failure and teardown ordering separately. Reserve
delivery, process churn and unload with notifications in flight for an
explicitly authorized disposable VM.
