#pragma once
#include <ntddk.h>
#include "../shared/EdrIoctl.h"

// Serialized PASSIVE_LEVEL calls. Buffered I/O supplies aligned resident
// storage valid until completion. Input and output may alias.
_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS EdrTelemetry(ULONG Code, const VOID *Input, SIZE_T InputSize,
                      VOID *Output, SIZE_T OutputSize, SIZE_T *Written);
