#pragma once
// Use the production ring, including locking boundaries, with WDK types.
// No kernel imports. This lock simulates exclusion only, never IRQL.
#include "../driver/EventQueue.h"

static EDR_PROCESS_EVENT Storage[EDR_QUEUE_CAPACITY];
static ULONG Allocations, Frees;
static BOOLEAN FailAllocation;

static PVOID
FakeAllocate(UINT64 flags, SIZE_T bytes, ULONG tag)
{
    if (FailAllocation || flags != POOL_FLAG_NON_PAGED ||
        bytes != sizeof(Storage) || tag != 'qrdE' || Allocations != Frees) {
        return NULL;
    }
    ++Allocations;
    return Storage;
}

static VOID
FakeFree(PVOID address, ULONG tag)
{
    if (address == Storage && tag == 'qrdE') {
        ++Frees;
    }
}

static VOID
FakeAcquire(KSPIN_LOCK *lock, KIRQL *irql)
{
    *irql = 0;
    while (InterlockedExchange64((volatile LONG64 *)lock, 1)) {
        YieldProcessor();
    }
}

#undef KeInitializeSpinLock
#undef KeAcquireSpinLock
#undef KeReleaseSpinLock
#define KeInitializeSpinLock(lock) (*(lock) = 0)
#define KeAcquireSpinLock FakeAcquire
#define KeReleaseSpinLock(lock, irql) \
    ((void)(irql), (void)InterlockedExchange64((volatile LONG64 *)(lock), 0))
#define ExAllocatePool2 FakeAllocate
#define ExFreePoolWithTag FakeFree
#include "../driver/EventQueue.c"
