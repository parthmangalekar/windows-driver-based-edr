#include "QueueSimulation.h"

// Only the test DLL can seed counters, while no other call is in flight.
__declspec(dllexport) VOID SeedCounters(VOID)
{
    Queue.Stats.Produced = Queue.Stats.Enqueued = Queue.Stats.Dequeued =
        Queue.Stats.Creations = Queue.Stats.Terminations =
        Queue.Stats.Dropped = (~0ULL) - 1;
}

__declspec(dllexport) ULONG Outstanding(VOID)
{
    return Allocations - Frees;
}

__declspec(dllexport) VOID SetAllocationFailure(BOOLEAN fail)
{
    FailAllocation = fail;
}
