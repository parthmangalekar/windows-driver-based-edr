#include <ntddk.h>
#include <wdf.h>
#include "ProcessMonitor.h"

DRIVER_INITIALIZE DriverEntry;
static EVT_WDF_DRIVER_UNLOAD EdrEvtDriverUnload;

// PASSIVE_LEVEL. The OS owns both arguments. Neither is retained here.
_Use_decl_annotations_
NTSTATUS
DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)
{
    WDF_DRIVER_CONFIG config;
    NTSTATUS status;

    WDF_DRIVER_CONFIG_INIT(&config, WDF_NO_EVENT_CALLBACK);
    config.DriverInitFlags |= WdfDriverInitNonPnpDriver;
    config.EvtDriverUnload = EdrEvtDriverUnload;

    status = WdfDriverCreate(DriverObject, RegistryPath,
                             WDF_NO_OBJECT_ATTRIBUTES, &config, WDF_NO_HANDLE);
    if (!NT_SUCCESS(status)) {
        DbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
                   "Edr: WdfDriverCreate failed (0x%08X)\n", (ULONG)status);
        return status;
    }

    // Last fallible step. On failure no notification is owned, and KMDF
    // cleans up its driver object when DriverEntry returns the failure.
    status = EdrStartProcessMonitor();
    if (!NT_SUCCESS(status)) {
        DbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
                   "Edr: process registration failed (0x%08X)\n", (ULONG)status);
        return status;
    }

    DbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL,
               "Edr: process notifications registered\n");
    return status;
}

// PASSIVE_LEVEL. KMDF owns the driver object until teardown completes.
_Use_decl_annotations_
static VOID
EdrEvtDriverUnload(WDFDRIVER Driver)
{
    NTSTATUS status;

    UNREFERENCED_PARAMETER(Driver);

    status = EdrStopProcessMonitor();
    if (!NT_SUCCESS(status)) {
        // Unload cannot be vetoed. An unpaired removal is a lifecycle defect.
        DbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
                   "Edr: process removal failed (0x%08X)\n", (ULONG)status);
        NT_ASSERT(NT_SUCCESS(status));
    }
}
