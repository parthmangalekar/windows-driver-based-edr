#pragma once

#include <basetsd.h>
#if defined(_KERNEL_MODE) || defined(_NTDDK_)
#include <ntddk.h>
#define EDR_OFFSET FIELD_OFFSET
#define EDR_LAYOUT_CHECK(expr) C_ASSERT(expr)
#else
#include <stddef.h>
#define EDR_OFFSET offsetof

#ifdef __cplusplus
#define EDR_LAYOUT_CHECK(expr) static_assert(expr, #expr)
#else
// The default MSVC C dialect predates _Static_assert.
#define EDR_CHECK_NAME_(line) EdrLayoutCheck##line
#define EDR_CHECK_NAME(line) EDR_CHECK_NAME_(line)
#define EDR_LAYOUT_CHECK(expr) typedef char EDR_CHECK_NAME(__LINE__)[(expr) ? 1 : -1]
#endif
#endif

// Little-endian protocol. See docs/protocol.md for validation rules.
#define EDR_PROTOCOL_VERSION 1u

typedef struct _EDR_TELEMETRY_BATCH_HEADER {
    UINT16 ProtocolVersion;
    UINT16 HeaderSize;
    UINT32 EventRecordSize;
    UINT64 EventCount;
    UINT64 DroppedEventCount;
    UINT64 BatchSequenceNumber;
} EDR_TELEMETRY_BATCH_HEADER;

#define EDR_PROCESS_EVENT_VERSION 1u
#define EDR_PROCESS_CREATE        1u
#define EDR_PROCESS_TERMINATE     2u

#define EDR_PROCESS_HAS_PARENT      0x0001u
#define EDR_PROCESS_IMAGE_TRUNCATED 0x0002u
#define EDR_PROCESS_IMAGE_EXACT     0x0004u
#define EDR_PROCESS_IMAGE_CAPACITY  260u

// Counted UTF-16 code units. Zero unused storage before sharing.
typedef struct _EDR_PROCESS_EVENT {
    UINT16 Version;
    UINT16 Type;
    UINT16 Flags;
    UINT16 ImageLengthBytes;
    UINT64 ProcessId;
    UINT64 ParentProcessId;
    INT64 TimestampUtc100ns;
    UINT16 ImageName[EDR_PROCESS_IMAGE_CAPACITY]; // Counted, no terminator required.
} EDR_PROCESS_EVENT;

EDR_LAYOUT_CHECK(sizeof(EDR_TELEMETRY_BATCH_HEADER) == 32);
EDR_LAYOUT_CHECK(__alignof(EDR_TELEMETRY_BATCH_HEADER) == 8);
EDR_LAYOUT_CHECK(EDR_OFFSET(EDR_TELEMETRY_BATCH_HEADER, ProtocolVersion) == 0);
EDR_LAYOUT_CHECK(EDR_OFFSET(EDR_TELEMETRY_BATCH_HEADER, HeaderSize) == 2);
EDR_LAYOUT_CHECK(EDR_OFFSET(EDR_TELEMETRY_BATCH_HEADER, EventRecordSize) == 4);
EDR_LAYOUT_CHECK(EDR_OFFSET(EDR_TELEMETRY_BATCH_HEADER, EventCount) == 8);
EDR_LAYOUT_CHECK(EDR_OFFSET(EDR_TELEMETRY_BATCH_HEADER, DroppedEventCount) == 16);
EDR_LAYOUT_CHECK(EDR_OFFSET(EDR_TELEMETRY_BATCH_HEADER, BatchSequenceNumber) == 24);

EDR_LAYOUT_CHECK(sizeof(EDR_PROCESS_EVENT) == 552);
EDR_LAYOUT_CHECK(__alignof(EDR_PROCESS_EVENT) == 8);
EDR_LAYOUT_CHECK(EDR_OFFSET(EDR_PROCESS_EVENT, Version) == 0);
EDR_LAYOUT_CHECK(EDR_OFFSET(EDR_PROCESS_EVENT, Type) == 2);
EDR_LAYOUT_CHECK(EDR_OFFSET(EDR_PROCESS_EVENT, Flags) == 4);
EDR_LAYOUT_CHECK(EDR_OFFSET(EDR_PROCESS_EVENT, ImageLengthBytes) == 6);
EDR_LAYOUT_CHECK(EDR_OFFSET(EDR_PROCESS_EVENT, ProcessId) == 8);
EDR_LAYOUT_CHECK(EDR_OFFSET(EDR_PROCESS_EVENT, ParentProcessId) == 16);
EDR_LAYOUT_CHECK(EDR_OFFSET(EDR_PROCESS_EVENT, TimestampUtc100ns) == 24);
EDR_LAYOUT_CHECK(EDR_OFFSET(EDR_PROCESS_EVENT, ImageName) == 32);

#undef EDR_LAYOUT_CHECK
#undef EDR_OFFSET
#undef EDR_CHECK_NAME
#undef EDR_CHECK_NAME_
