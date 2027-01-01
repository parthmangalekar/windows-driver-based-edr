#pragma once
#include <ntddk.h>

// DriverEntry prepares an unpublished endpoint before monitor registration.
// Publish only after all fallible work. Quiesce before monitor rundown.
_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS EdrControlPrepare(VOID);
_IRQL_requires_(PASSIVE_LEVEL)
VOID EdrControlPublish(VOID);
_IRQL_requires_(PASSIVE_LEVEL)
VOID EdrControlAbort(VOID);
_IRQL_requires_(PASSIVE_LEVEL)
VOID EdrControlStop(VOID);
