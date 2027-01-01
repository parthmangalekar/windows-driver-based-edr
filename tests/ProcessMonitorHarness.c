// User-mode simulation. Use real WDK types, replacing OS calls only in
// this translation unit. Each scenario runs in a fresh process.
#include <ntddk.h>
#include <wdf.h>
#include "../driver/ProcessEvent.c"
#include "QueueSimulation.h"

static NTSTATUS FrameworkStatus, RegisterStatus, RemoveStatus;
static PFN_WDF_DRIVER_UNLOAD Unload;
static PCREATE_PROCESS_NOTIFY_ROUTINE_EX Registered;
static ULONG Starts, Stops, Errors, Messages;
static BOOLEAN DuringTransition;
static EDR_PROCESS_EVENT LastEvent;
static BOOLEAN SimulateControlFailure, Prepared, Published, Purged;
static ULONG Aborts;

NTSTATUS EdrControlPrepare(VOID)
{
    Prepared = !SimulateControlFailure;
    return SimulateControlFailure ? STATUS_INSUFFICIENT_RESOURCES : STATUS_SUCCESS;
}

VOID EdrControlPublish(VOID)
{
    Published = (BOOLEAN)(Prepared && Registered && Queue.Records);
}

VOID EdrControlStop(VOID)
{
    Purged = (BOOLEAN)(Published && Registered && Queue.Records);
}

VOID EdrControlAbort(VOID)
{
    ++Aborts;
    Prepared = FALSE;
}

static NTSTATUS
FakeFramework(PWDF_DRIVER_CONFIG config)
{
    if (config->DriverInitFlags != WdfDriverInitNonPnpDriver ||
        config->EvtDriverDeviceAdd != NULL || config->EvtDriverUnload == NULL) {
        return STATUS_INVALID_PARAMETER;
    }
    Unload = config->EvtDriverUnload;
    return FrameworkStatus;
}

static NTSTATUS
FakeNotify(PCREATE_PROCESS_NOTIFY_ROUTINE_EX routine, BOOLEAN remove)
{
    if (!remove) {
        ++Starts;
        if (NT_SUCCESS(RegisterStatus)) {
            Registered = routine;
            if (DuringTransition) {
                routine(NULL, (HANDLE)42, NULL);
            }
        }
        return RegisterStatus;
    }

    ++Stops;
    if (routine != Registered) {
        return STATUS_INVALID_PARAMETER;
    }
    if (NT_SUCCESS(RemoveStatus)) {
        if (DuringTransition) {
            routine(NULL, (HANDLE)43, NULL);
        }
        Registered = NULL;
    }
    return RemoveStatus;
}

static BOOLEAN
ObserveBuild(EDR_PROCESS_EVENT *event, UINT16 type, UINT64 pid, INT64 time,
             UINT64 parent, const UNICODE_STRING *image, BOOLEAN exact)
{
    BOOLEAN result = EdrBuildProcessEvent(event, type, pid, time, parent, image, exact);
    LastEvent = *event;
    return result;
}

#define EdrBuildProcessEvent ObserveBuild
#define KeQuerySystemTimePrecise(now) ((now)->QuadPart = 133700000000000001LL)
#define PsSetCreateProcessNotifyRoutineEx FakeNotify
#define WDF_DRIVER_CONFIG_INIT(config, add) do { \
    RtlZeroMemory((config), sizeof(*(config))); \
    (config)->EvtDriverDeviceAdd = (add); \
} while (0)
#define WdfDriverCreate(obj, path, attrs, config, out) \
    ((void)(obj), (void)(path), FakeFramework(config))
#define DbgPrintEx(component, level, ...) \
    ((level) == DPFLTR_ERROR_LEVEL ? ++Errors : ++Messages)
#include "../driver/ProcessMonitor.c"
#include "../driver/Driver.c"

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

int main(int argc, char **argv)
{
    DRIVER_OBJECT driver = {0};
    UNICODE_STRING path = {0};
    UNICODE_STRING image = RTL_CONSTANT_STRING(L"sample.exe");
    PS_CREATE_NOTIFY_INFO info = {0};
    NTSTATUS status;

    CHECK(argc == 2);
    if (strcmp(argv[1], "control") == 0) {
        SimulateControlFailure = TRUE;
        CHECK(DriverEntry(&driver, &path) == STATUS_INSUFFICIENT_RESOURCES);
        CHECK(!Prepared && !Published && !Aborts && !Starts && !Allocations && Errors == 1);
        return 0;
    }
    if (strcmp(argv[1], "allocation") == 0) {
        FailAllocation = TRUE;
        CHECK(DriverEntry(&driver, &path) == STATUS_INSUFFICIENT_RESOURCES);
        CHECK(!Starts && !Registered && !Allocations && !Frees && Errors == 1);
        CHECK(Aborts == 1 && !Published);
        return 0;
    }
    if (strcmp(argv[1], "framework") == 0) {
        FrameworkStatus = STATUS_INSUFFICIENT_RESOURCES;
        CHECK(DriverEntry(&driver, &path) == FrameworkStatus);
        CHECK(!Starts && !Registered && !Stops && Errors == 1);
        return 0;
    }
    if (strcmp(argv[1], "denied") == 0 || strcmp(argv[1], "slots") == 0) {
        RegisterStatus = argv[1][0] == 'd' ? STATUS_ACCESS_DENIED : STATUS_INVALID_PARAMETER;
        CHECK(DriverEntry(&driver, &path) == RegisterStatus);
        CHECK(Starts == 1 && !Registered && !EdrRegistered && Errors == 1);
        CHECK(EdrStopProcessMonitor() == STATUS_SUCCESS && !Stops);
        CHECK(Allocations == 1 && Frees == 1 && !Queue.Records);
        CHECK(Aborts == 1 && !Published);
        return 0;
    }

    DuringTransition = (BOOLEAN)(strcmp(argv[1], "transition") == 0);
    status = DriverEntry(&driver, &path);
    CHECK(status == STATUS_SUCCESS && Unload && Registered && EdrRegistered);
    CHECK(Published && !Aborts);
    CHECK(Starts == 1 && !Errors && Messages == 1);
    if (strcmp(argv[1], "pairing") == 0) {
        CHECK(EdrStartProcessMonitor() == STATUS_INVALID_DEVICE_STATE && Starts == 1);
    } else if (strcmp(argv[1], "removal") == 0) {
        RemoveStatus = STATUS_INVALID_PARAMETER;
        Unload(NULL);
        CHECK(Stops == 1 && Registered && EdrRegistered && Errors == 1 && Messages == 1);
        CHECK(Queue.Records && !Queue.Stopped && !Frees);
        return 0;
    } else if (DuringTransition) {
        CHECK(Queue.Stats.Terminations == 1 && LastEvent.ProcessId == 42);
    } else if (strcmp(argv[1], "events") == 0) {
        info.Size = sizeof(info);
        info.ParentProcessId = (HANDLE)99;
        info.FileOpenNameAvailable = 1;
        info.ImageFileName = &image;
        info.CreationStatus = STATUS_ACCESS_DENIED;
        Registered(NULL, (HANDLE)0x100000001ULL, &info);
        CHECK(info.CreationStatus == STATUS_ACCESS_DENIED);
        CHECK(LastEvent.Type == EDR_PROCESS_CREATE && LastEvent.ProcessId == 0x100000001ULL);
        CHECK(LastEvent.TimestampUtc100ns == 133700000000000001LL);
        CHECK(LastEvent.ParentProcessId == 99 && LastEvent.ImageLengthBytes == image.Length);
        CHECK(LastEvent.Flags == (EDR_PROCESS_HAS_PARENT | EDR_PROCESS_IMAGE_EXACT));
        CHECK(memcmp(LastEvent.ImageName, image.Buffer, image.Length) == 0);
        CHECK(memcmp(&Storage[0], &LastEvent, sizeof(LastEvent)) == 0);
        Registered(NULL, (HANDLE)101, NULL);
        CHECK(LastEvent.Type == EDR_PROCESS_TERMINATE && LastEvent.ProcessId == 101);
        CHECK(!LastEvent.Flags && !LastEvent.ParentProcessId && !LastEvent.ImageLengthBytes);
        CHECK(Queue.Stats.Creations == 1 && Queue.Stats.Terminations == 1 && Messages == 1);
    } else {
        return __LINE__;
    }
    Unload(NULL);
    CHECK(!Registered && !EdrRegistered && Stops == 1 && !Errors && Messages == 3);
    CHECK(EdrStopProcessMonitor() == STATUS_SUCCESS && Stops == 1);
    CHECK(Allocations == 1 && Frees == 1 && !Queue.Records);
    CHECK(Purged);
    if (DuringTransition) {
        CHECK(Queue.Stats.Terminations == 2 && LastEvent.ProcessId == 43);
        CHECK(Queue.Stats.Discarded == 2);
    }
    return 0;
}
