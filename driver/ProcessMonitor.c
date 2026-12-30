#include "ProcessMonitor.h"
#include "ProcessEvent.h"
#include "EventQueue.h"

// Only lifecycle code touches registration ownership. Counters are ready
// before registration, including callbacks delivered before start returns.
static BOOLEAN EdrRegistered;

// PASSIVE_LEVEL with normal kernel APCs disabled. Borrow inputs only for
// this call. Publish only a complete, self-contained value.
_IRQL_requires_(PASSIVE_LEVEL)
static VOID
EdrProcessNotify(
    _Inout_ PEPROCESS Process,
    _In_ HANDLE ProcessId,
    _Inout_opt_ PPS_CREATE_NOTIFY_INFO CreateInfo
    )
{
    LARGE_INTEGER now;
    EDR_PROCESS_EVENT event;

    UNREFERENCED_PARAMETER(Process);
    KeQuerySystemTimePrecise(&now);
    if (EdrBuildProcessEvent(
            &event,
            CreateInfo ? EDR_PROCESS_CREATE : EDR_PROCESS_TERMINATE,
            (UINT64)(ULONG_PTR)ProcessId,
            now.QuadPart,
            CreateInfo ? (UINT64)(ULONG_PTR)CreateInfo->ParentProcessId : 0,
            CreateInfo ? CreateInfo->ImageFileName : NULL,
            (BOOLEAN)(CreateInfo && CreateInfo->FileOpenNameAvailable))) {
        (void)EdrQueueEnqueue(&event);
    }
}

_Use_decl_annotations_
NTSTATUS
EdrStartProcessMonitor(VOID)
{
    NTSTATUS status;

    if (EdrRegistered) {
        return STATUS_INVALID_DEVICE_STATE;
    }

    status = EdrQueueInitialize();
    if (!NT_SUCCESS(status)) {
        DbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
                   "Edr: queue initialization failed (0x%08X)\n", (ULONG)status);
        return status;
    }
    status = PsSetCreateProcessNotifyRoutineEx(EdrProcessNotify, FALSE);
    if (NT_SUCCESS(status)) {
        EdrRegistered = TRUE;
    } else {
        EdrQueueCleanup();
        DbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
                   "Edr: process registration failed (0x%08X)\n", (ULONG)status);
    }
    return status;
}

_Use_decl_annotations_
NTSTATUS
EdrStopProcessMonitor(VOID)
{
    NTSTATUS status;

    if (!EdrRegistered) {
        return STATUS_SUCCESS;
    }

    // No locks held. Successful removal drains all in-flight invocations.
    status = PsSetCreateProcessNotifyRoutineEx(EdrProcessNotify, TRUE);
    if (NT_SUCCESS(status)) {
        EDR_QUEUE_STATS stats;
        EdrRegistered = FALSE;
        EdrQueueShutdown();
        EdrQueueSnapshot(&stats);
        DbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
                   "Edr: process notifications stopped, creates=%I64u exits=%I64u\n",
                   stats.Creations, stats.Terminations);
        DbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
                   "Edr: produced=%I64u enqueued=%I64u dropped=%I64u dequeued=%I64u "
                   "high_water=%lu remaining_discarded=%I64u\n",
                   stats.Produced, stats.Enqueued, stats.Dropped, stats.Dequeued,
                   stats.HighWater, stats.Discarded);
        EdrQueueCleanup();
    }
    return status;
}
