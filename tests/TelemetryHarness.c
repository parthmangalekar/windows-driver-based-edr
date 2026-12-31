// Independent DLL for in-place buffered requests. No real device is opened.
#include "QueueSimulation.h"
#include "../driver/Telemetry.c"

__declspec(dllexport) VOID SetSequence(UINT64 sequence)
{
    NextSequence = sequence;
}
