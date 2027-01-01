#include "Control.h"
#include <wdf.h>
#include "Telemetry.h"

static WDFDEVICE Device;
static WDFQUEUE Requests;
static EVT_WDF_DEVICE_FILE_CREATE EdrOpen;
static EVT_WDF_IO_QUEUE_IO_DEVICE_CONTROL EdrIoControl;

// PASSIVE_LEVEL. The device ACL and exclusivity are enforced on create.
// Reject child names and opens without data read access.
_Use_decl_annotations_
static VOID
EdrOpen(WDFDEVICE Target, WDFREQUEST Request, WDFFILEOBJECT File)
{
    WDF_REQUEST_PARAMETERS params;
    PUNICODE_STRING name = WdfFileObjectGetFileName(File);
    UNREFERENCED_PARAMETER(Target);

    WDF_REQUEST_PARAMETERS_INIT(&params);
    WdfRequestGetParameters(Request, &params);
    if (name && name->Length) {
        WdfRequestComplete(Request, STATUS_OBJECT_NAME_INVALID);
    } else if (!(params.Parameters.Create.SecurityContext->DesiredAccess & FILE_READ_DATA)) {
        WdfRequestComplete(Request, STATUS_ACCESS_DENIED);
    } else {
        WdfRequestComplete(Request, STATUS_SUCCESS);
    }
}

// Passive sequential dispatch. Never pend or retain buffers. The framework
// owns the system buffer until this single completion.
_Use_decl_annotations_
static VOID
EdrIoControl(WDFQUEUE IoQueue, WDFREQUEST Request, size_t OutputSize,
             size_t InputSize, ULONG Code)
{
    NTSTATUS status;
    PVOID input, output;
    SIZE_T written = 0;
    UNREFERENCED_PARAMETER(IoQueue);

    if (Code != EDR_IOCTL_READ && Code != EDR_IOCTL_INFO && Code != EDR_IOCTL_STATS) {
        status = STATUS_INVALID_DEVICE_REQUEST;
    } else if (InputSize != sizeof(EDR_REQUEST)) {
        status = STATUS_INVALID_PARAMETER;
    } else if (!OutputSize) {
        status = STATUS_BUFFER_TOO_SMALL;
    } else {
        status = WdfRequestRetrieveInputBuffer(Request, InputSize, &input, NULL);
        if (NT_SUCCESS(status)) {
            status = WdfRequestRetrieveOutputBuffer(Request, OutputSize, &output, NULL);
            if (NT_SUCCESS(status)) {
                status = EdrTelemetry(Code, input, InputSize, output, OutputSize, &written);
            }
        }
    }
    WdfRequestCompleteWithInformation(Request, status, written);
}

_Use_decl_annotations_
NTSTATUS
EdrControlPrepare(VOID)
{
    DECLARE_CONST_UNICODE_STRING(sddl, L"D:P(A;;GR;;;SY)(A;;GR;;;BA)");
    DECLARE_CONST_UNICODE_STRING(name, EDR_NT_NAME);
    DECLARE_CONST_UNICODE_STRING(link, EDR_DOS_NAME);
    WDF_OBJECT_ATTRIBUTES attrs;
    WDF_FILEOBJECT_CONFIG files;
    WDF_IO_QUEUE_CONFIG config;
    NTSTATUS status;
    PWDFDEVICE_INIT init = WdfControlDeviceInitAllocate(WdfGetDriver(), &sddl);
    if (!init) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    WdfDeviceInitSetDeviceType(init, EDR_DEVICE_TYPE);
    WdfDeviceInitSetCharacteristics(init, FILE_DEVICE_SECURE_OPEN, TRUE);
    WdfDeviceInitSetExclusive(init, TRUE);
    WDF_FILEOBJECT_CONFIG_INIT(&files, EdrOpen, WDF_NO_EVENT_CALLBACK, WDF_NO_EVENT_CALLBACK);
    WdfDeviceInitSetFileObjectConfig(init, &files, WDF_NO_OBJECT_ATTRIBUTES);
    status = WdfDeviceInitAssignName(init, &name);
    if (NT_SUCCESS(status)) {
        WDF_OBJECT_ATTRIBUTES_INIT(&attrs);
        attrs.ExecutionLevel = WdfExecutionLevelPassive;
        attrs.SynchronizationScope = WdfSynchronizationScopeNone;
        status = WdfDeviceCreate(&init, &attrs, &Device);
    }
    if (!NT_SUCCESS(status)) {
        if (init) {
            WdfDeviceInitFree(init);
        }
        return status;
    }

    WDF_IO_QUEUE_CONFIG_INIT_DEFAULT_QUEUE(&config, WdfIoQueueDispatchSequential);
    config.PowerManaged = WdfFalse;
    config.EvtIoDeviceControl = EdrIoControl;
    status = WdfIoQueueCreate(Device, &config, WDF_NO_OBJECT_ATTRIBUTES, &Requests);
    if (NT_SUCCESS(status)) {
        status = WdfDeviceCreateSymbolicLink(Device, &link);
    }
    if (!NT_SUCCESS(status)) {
        EdrControlAbort();
    }
    return status;
}

_Use_decl_annotations_
VOID
EdrControlAbort(VOID)
{
    // Only before publication. Children and link belong to the device.
    WdfObjectDelete(Device);
    Requests = NULL;
    Device = NULL;
}

_Use_decl_annotations_
VOID
EdrControlPublish(VOID)
{
    WdfControlFinishInitializing(Device);
}

_Use_decl_annotations_
VOID
EdrControlStop(VOID)
{
    // No lock held. KMDF deletes this non-PnP-only device after unload.
    WdfIoQueuePurgeSynchronously(Requests);
}
