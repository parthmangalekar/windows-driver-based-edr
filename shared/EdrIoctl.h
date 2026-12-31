#pragma once

// Include ntddk.h (kernel) or windows.h and winioctl.h (user) first.
#include "EdrProtocol.h"

#define EDR_NT_NAME L"\\Device\\EdrTelemetry"
#define EDR_DOS_NAME L"\\DosDevices\\Global\\EdrTelemetry"
#define EDR_USER_PATH L"\\\\.\\Global\\EdrTelemetry"
#define EDR_DEVICE_TYPE 0x8000u
#define EDR_MAX_BATCH 64u
#define EDR_IOCTL_INFO CTL_CODE(EDR_DEVICE_TYPE, 0x800u, METHOD_BUFFERED, FILE_READ_ACCESS)
#define EDR_IOCTL_READ CTL_CODE(EDR_DEVICE_TYPE, 0x801u, METHOD_BUFFERED, FILE_READ_ACCESS)
#define EDR_IOCTL_STATS CTL_CODE(EDR_DEVICE_TYPE, 0x802u, METHOD_BUFFERED, FILE_READ_ACCESS)

typedef struct _EDR_REQUEST {
    UINT16 Version;
    UINT16 Size;
    UINT32 MaxEvents;
} EDR_REQUEST;

typedef struct _EDR_PROTOCOL_INFO {
    UINT16 Version;
    UINT16 Size;
    UINT32 HeaderSize;
    UINT32 EventSize;
    UINT32 MaxEvents;
    UINT32 StatsSize;
    UINT32 Capacity;
} EDR_PROTOCOL_INFO;

typedef struct _EDR_STATS {
    UINT16 Version;
    UINT16 Size;
    UINT32 Capacity;
    UINT32 Depth;
    UINT32 HighWater;
    UINT64 Produced;
    UINT64 Enqueued;
    UINT64 Dequeued;
    UINT64 Dropped;
    UINT64 Discarded;
    UINT64 Creations;
    UINT64 Terminations;
    UINT64 NextSequence;
} EDR_STATS;

C_ASSERT(sizeof(EDR_REQUEST) == 8);
C_ASSERT(__alignof(EDR_REQUEST) == 4);
C_ASSERT(FIELD_OFFSET(EDR_REQUEST, Version) == 0);
C_ASSERT(FIELD_OFFSET(EDR_REQUEST, Size) == 2);
C_ASSERT(FIELD_OFFSET(EDR_REQUEST, MaxEvents) == 4);
C_ASSERT(sizeof(EDR_PROTOCOL_INFO) == 24);
C_ASSERT(__alignof(EDR_PROTOCOL_INFO) == 4);
C_ASSERT(FIELD_OFFSET(EDR_PROTOCOL_INFO, Version) == 0);
C_ASSERT(FIELD_OFFSET(EDR_PROTOCOL_INFO, Size) == 2);
C_ASSERT(FIELD_OFFSET(EDR_PROTOCOL_INFO, HeaderSize) == 4);
C_ASSERT(FIELD_OFFSET(EDR_PROTOCOL_INFO, EventSize) == 8);
C_ASSERT(FIELD_OFFSET(EDR_PROTOCOL_INFO, MaxEvents) == 12);
C_ASSERT(FIELD_OFFSET(EDR_PROTOCOL_INFO, StatsSize) == 16);
C_ASSERT(FIELD_OFFSET(EDR_PROTOCOL_INFO, Capacity) == 20);
C_ASSERT(sizeof(EDR_STATS) == 80);
C_ASSERT(__alignof(EDR_STATS) == 8);
C_ASSERT(FIELD_OFFSET(EDR_STATS, Version) == 0);
C_ASSERT(FIELD_OFFSET(EDR_STATS, Size) == 2);
C_ASSERT(FIELD_OFFSET(EDR_STATS, Capacity) == 4);
C_ASSERT(FIELD_OFFSET(EDR_STATS, Depth) == 8);
C_ASSERT(FIELD_OFFSET(EDR_STATS, HighWater) == 12);
C_ASSERT(FIELD_OFFSET(EDR_STATS, Produced) == 16);
C_ASSERT(FIELD_OFFSET(EDR_STATS, Enqueued) == 24);
C_ASSERT(FIELD_OFFSET(EDR_STATS, Dequeued) == 32);
C_ASSERT(FIELD_OFFSET(EDR_STATS, Dropped) == 40);
C_ASSERT(FIELD_OFFSET(EDR_STATS, Discarded) == 48);
C_ASSERT(FIELD_OFFSET(EDR_STATS, Creations) == 56);
C_ASSERT(FIELD_OFFSET(EDR_STATS, Terminations) == 64);
C_ASSERT(FIELD_OFFSET(EDR_STATS, NextSequence) == 72);
