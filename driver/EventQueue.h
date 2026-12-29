#pragma once

#include <ntddk.h>
#include "../shared/EdrProtocol.h"

#define EDR_QUEUE_CAPACITY 1024u

typedef struct _EDR_QUEUE_STATS {
    UINT64 Produced, Enqueued, Dequeued, Dropped, Discarded;
    UINT64 Creations, Terminations;
    ULONG Depth, Capacity, HighWater;
} EDR_QUEUE_STATS;

// One stream. Serialize lifetime externally. Initialize before publishing,
// shut down after callback and consumer rundown, then clean up exactly once.
_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS EdrQueueInitialize(VOID);
_IRQL_requires_(PASSIVE_LEVEL)
VOID EdrQueueShutdown(VOID);
_IRQL_requires_(PASSIVE_LEVEL)
VOID EdrQueueCleanup(VOID);

// Only call after successful initialization. All arguments must be resident,
// owned by the caller, and valid throughout the call. No pointers escape.
_IRQL_requires_(PASSIVE_LEVEL)
BOOLEAN EdrQueueEnqueue(_In_ const EDR_PROCESS_EVENT *Event);

// One serialized consumer. Count is in records. Return complete records only.
_IRQL_requires_(PASSIVE_LEVEL)
ULONG EdrQueueDequeue(_Out_writes_to_(Count, return) EDR_PROCESS_EVENT *Events,
                      _In_ ULONG Count);
_IRQL_requires_(PASSIVE_LEVEL)
VOID EdrQueueSnapshot(_Out_ EDR_QUEUE_STATS *Stats);
