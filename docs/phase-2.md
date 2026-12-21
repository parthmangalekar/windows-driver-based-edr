# Phase 2 · Process monitoring

Phase 2.1 defines the internal event and the design below. The driver still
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
may reference shared state after releasing its lifetime protection. Phase 2.1
allocates no storage and defines no transport.

## Verification still required

Use synthetic inputs for missing and oversized names, malformed lengths,
parent absence and termination. Exercise registration failure and teardown
ordering separately. Only an explicitly authorized disposable VM can verify
delivery, concurrent process churn and unload with notifications in flight.
