#include "EventQueue.h"

#define EDR_QUEUE_TAG 'qrdE'
#define EDR_STORAGE_BYTES (EDR_QUEUE_CAPACITY * sizeof(EDR_PROCESS_EVENT))

// Nonpaged static state. Lock protects all published state. Tail is derived.
static struct {
    KSPIN_LOCK Lock;
    EDR_PROCESS_EVENT *Records;
    EDR_QUEUE_STATS Stats;
    ULONG Head;
    BOOLEAN Stopped;
} Queue;

C_ASSERT(EDR_STORAGE_BYTES == 565248);
C_ASSERT(sizeof(Queue) == 96);

static VOID
IncrementSaturated(UINT64 *Value)
{
    if (*Value != (~0ULL)) {
        ++*Value;
    }
}

_Use_decl_annotations_
NTSTATUS
EdrQueueInitialize(VOID)
{
    if (Queue.Records != NULL) {
        return STATUS_INVALID_DEVICE_STATE;
    }
    RtlZeroMemory(&Queue, sizeof(Queue));
    KeInitializeSpinLock(&Queue.Lock);
    Queue.Stats.Capacity = EDR_QUEUE_CAPACITY;
    Queue.Records = ExAllocatePool2(POOL_FLAG_NON_PAGED, EDR_STORAGE_BYTES, EDR_QUEUE_TAG);
    return Queue.Records ? STATUS_SUCCESS : STATUS_INSUFFICIENT_RESOURCES;
}

_Use_decl_annotations_
BOOLEAN
EdrQueueEnqueue(const EDR_PROCESS_EVENT *Event)
{
    KIRQL irql;
    BOOLEAN accepted = FALSE;
    EDR_QUEUE_STATS *s = &Queue.Stats;

    KeAcquireSpinLock(&Queue.Lock, &irql);
    if (Queue.Records && !Queue.Stopped) {
        IncrementSaturated(&s->Produced);
        if (Event->Type == EDR_PROCESS_CREATE) {
            IncrementSaturated(&s->Creations);
        } else {
            IncrementSaturated(&s->Terminations);
        }
        if (s->Depth == EDR_QUEUE_CAPACITY) {
            IncrementSaturated(&s->Dropped);
        } else {
            ULONG tail = (Queue.Head + s->Depth) % EDR_QUEUE_CAPACITY;
            Queue.Records[tail] = *Event;
            IncrementSaturated(&s->Enqueued);
            if (++s->Depth > s->HighWater) {
                s->HighWater = s->Depth;
            }
            accepted = TRUE;
        }
    }
    KeReleaseSpinLock(&Queue.Lock, irql);
    return accepted;
}

_Use_decl_annotations_
ULONG
EdrQueueDequeue(EDR_PROCESS_EVENT *Events, ULONG Count)
{
    KIRQL irql;
    ULONG copied = 0;

    // Reacquire per record. Producers can run between copies. Even with
    // continuous refill, one call cannot drain more than one ring.
    while (copied < Count && copied < EDR_QUEUE_CAPACITY) {
        KeAcquireSpinLock(&Queue.Lock, &irql);
        if (!Queue.Stats.Depth || Queue.Stopped) {
            KeReleaseSpinLock(&Queue.Lock, irql);
            break;
        }
        Events[copied++] = Queue.Records[Queue.Head];
        Queue.Head = (Queue.Head + 1) % EDR_QUEUE_CAPACITY;
        --Queue.Stats.Depth;
        IncrementSaturated(&Queue.Stats.Dequeued);
        KeReleaseSpinLock(&Queue.Lock, irql);
    }
    return copied;
}

_Use_decl_annotations_
VOID
EdrQueueSnapshot(EDR_QUEUE_STATS *Stats)
{
    KIRQL irql;
    KeAcquireSpinLock(&Queue.Lock, &irql);
    *Stats = Queue.Stats;
    KeReleaseSpinLock(&Queue.Lock, irql);
}

_Use_decl_annotations_
VOID
EdrQueueShutdown(VOID)
{
    KIRQL irql;
    KeAcquireSpinLock(&Queue.Lock, &irql);
    if (!Queue.Stopped) {
        Queue.Stopped = TRUE;
        Queue.Stats.Discarded = Queue.Stats.Depth;
        Queue.Stats.Depth = 0;
    }
    KeReleaseSpinLock(&Queue.Lock, irql);
}

_Use_decl_annotations_
VOID
EdrQueueCleanup(VOID)
{
    // Exclusive lifetime owner only. No concurrent callers remain.
    if (Queue.Records) {
        EDR_PROCESS_EVENT *records = Queue.Records;
        EdrQueueShutdown();
        Queue.Records = NULL;
        ExFreePoolWithTag(records, EDR_QUEUE_TAG);
    }
}
