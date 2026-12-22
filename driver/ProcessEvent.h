#pragma once

#include <ntddk.h>

#define EDR_PROCESS_EVENT_VERSION 1u
#define EDR_PROCESS_CREATE        1u
#define EDR_PROCESS_TERMINATE     2u

#define EDR_PROCESS_HAS_PARENT      0x0001u
#define EDR_PROCESS_IMAGE_TRUNCATED 0x0002u
#define EDR_PROCESS_IMAGE_EXACT     0x0004u
#define EDR_PROCESS_IMAGE_CAPACITY  260u

// Driver-private value. Zero before filling. No borrowed callback storage.
typedef struct _EDR_PROCESS_EVENT {
    UINT16 Version;
    UINT16 Type;
    UINT16 Flags;
    UINT16 ImageLengthBytes;
    UINT64 ProcessId;
    UINT64 ParentProcessId;
    INT64 TimestampUtc100ns;
    WCHAR ImageName[EDR_PROCESS_IMAGE_CAPACITY]; // Counted, no terminator required.
} EDR_PROCESS_EVENT;

C_ASSERT(sizeof(WCHAR) == 2);
C_ASSERT(sizeof(((EDR_PROCESS_EVENT *)0)->ImageName) <= MAXUSHORT);
C_ASSERT(FIELD_OFFSET(EDR_PROCESS_EVENT, Version) == 0);
C_ASSERT(FIELD_OFFSET(EDR_PROCESS_EVENT, Type) == 2);
C_ASSERT(FIELD_OFFSET(EDR_PROCESS_EVENT, Flags) == 4);
C_ASSERT(FIELD_OFFSET(EDR_PROCESS_EVENT, ImageLengthBytes) == 6);
C_ASSERT(FIELD_OFFSET(EDR_PROCESS_EVENT, ProcessId) == 8);
C_ASSERT(FIELD_OFFSET(EDR_PROCESS_EVENT, ParentProcessId) == 16);
C_ASSERT(FIELD_OFFSET(EDR_PROCESS_EVENT, TimestampUtc100ns) == 24);
C_ASSERT(FIELD_OFFSET(EDR_PROCESS_EVENT, ImageName) == 32);
C_ASSERT(__alignof(EDR_PROCESS_EVENT) == 8);
C_ASSERT(sizeof(EDR_PROCESS_EVENT) == 552);
