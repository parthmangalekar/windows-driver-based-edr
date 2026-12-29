#pragma once

#ifdef EDR_USER_MODE_TEST
#include <windows.h>
#include <winternl.h>
#else
#include <ntddk.h>
#endif

#include "../shared/EdrProtocol.h"

C_ASSERT(sizeof(WCHAR) == sizeof(UINT16));

// PASSIVE_LEVEL. Caller owns exclusive output and stable, non-overlapping
// kernel inputs for the call. No pointers escape. Zero parent means unknown.
// FALSE for null output or unknown type. Any supplied output is cleared first.
BOOLEAN
EdrBuildProcessEvent(
    EDR_PROCESS_EVENT *Event,
    UINT16 Type,
    UINT64 ProcessId,
    INT64 TimestampUtc100ns,
    UINT64 ParentProcessId,
    const UNICODE_STRING *Image,
    BOOLEAN FileOpenNameAvailable
    );
