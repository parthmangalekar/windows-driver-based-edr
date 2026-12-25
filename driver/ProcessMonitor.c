#include "ProcessMonitor.h"
#include "ProcessEvent.h"

// Only lifecycle code touches registration ownership. Counters are ready
// before registration, including callbacks delivered before start returns.
static BOOLEAN EdrRegistered;
static volatile LONG64 EdrCreations;
static volatile LONG64 EdrTerminations;

// PASSIVE_LEVEL with normal kernel APCs disabled. Borrow inputs only for
// this call. Each invocation owns its event and discards it before return.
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
        if (event.Type == EDR_PROCESS_CREATE) {
            InterlockedIncrement64(&EdrCreations);
        } else {
            InterlockedIncrement64(&EdrTerminations);
        }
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

    EdrCreations = 0;
    EdrTerminations = 0;
    status = PsSetCreateProcessNotifyRoutineEx(EdrProcessNotify, FALSE);
    if (NT_SUCCESS(status)) {
        EdrRegistered = TRUE;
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
        EdrRegistered = FALSE;
        DbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
                   "Edr: process notifications stopped, creates=%I64d exits=%I64d\n",
                   EdrCreations, EdrTerminations);
    }
    return status;
}
