#pragma once

#include <ntddk.h>

// Serialized by DriverEntry and EvtDriverUnload at PASSIVE_LEVEL.
// Only a successful start owns a registration. Stop waits for callbacks.
_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS EdrStartProcessMonitor(VOID);

_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS EdrStopProcessMonitor(VOID);
