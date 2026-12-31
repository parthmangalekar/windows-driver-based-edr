#include "Telemetry.h"
#include "EventQueue.h"

// One stream per loaded image. Only the sequential queue advances it.
static UINT64 NextSequence;

_Use_decl_annotations_
NTSTATUS
EdrTelemetry(ULONG Code, const VOID *Input, SIZE_T InputSize,
             VOID *Output, SIZE_T OutputSize, SIZE_T *Written)
{
    EDR_REQUEST request;
    EDR_QUEUE_STATS stats;
    *Written = 0;
    if (Code != EDR_IOCTL_READ && Code != EDR_IOCTL_INFO && Code != EDR_IOCTL_STATS) {
        return STATUS_INVALID_DEVICE_REQUEST;
    }
    if (!Input || InputSize != sizeof(request)) {
        return STATUS_INVALID_PARAMETER;
    }
    RtlCopyMemory(&request, Input, sizeof(request));
    if (request.Version != EDR_PROTOCOL_VERSION) {
        return STATUS_REVISION_MISMATCH;
    }
    if (request.Size != sizeof(request) ||
        (Code != EDR_IOCTL_READ && request.MaxEvents != 0)) {
        return STATUS_INVALID_PARAMETER;
    }
    if (Code == EDR_IOCTL_INFO) {
        EDR_PROTOCOL_INFO info = {
            EDR_PROTOCOL_VERSION, sizeof(info), sizeof(EDR_TELEMETRY_BATCH_HEADER),
            sizeof(EDR_PROCESS_EVENT), EDR_MAX_BATCH, sizeof(EDR_STATS), EDR_QUEUE_CAPACITY
        };
        if (!Output || OutputSize < sizeof(info)) {
            return STATUS_BUFFER_TOO_SMALL;
        }
        RtlCopyMemory(Output, &info, sizeof(info));
        *Written = sizeof(info);
    } else if (Code == EDR_IOCTL_STATS) {
        EDR_STATS result = {0};
        if (!Output || OutputSize < sizeof(result)) {
            return STATUS_BUFFER_TOO_SMALL;
        }
        EdrQueueSnapshot(&stats);
        result.Version = EDR_PROTOCOL_VERSION;
        result.Size = sizeof(result);
        result.Capacity = stats.Capacity;
        result.Depth = stats.Depth;
        result.HighWater = stats.HighWater;
        result.Produced = stats.Produced;
        result.Enqueued = stats.Enqueued;
        result.Dequeued = stats.Dequeued;
        result.Dropped = stats.Dropped;
        result.Discarded = stats.Discarded;
        result.Creations = stats.Creations;
        result.Terminations = stats.Terminations;
        result.NextSequence = NextSequence;
        RtlCopyMemory(Output, &result, sizeof(result));
        *Written = sizeof(result);
    } else {
        EDR_TELEMETRY_BATCH_HEADER header = {0};
        EDR_PROCESS_EVENT *records;
        if (request.MaxEvents == 0 || request.MaxEvents > EDR_MAX_BATCH) {
            return STATUS_INVALID_PARAMETER;
        }
        if (!Output || OutputSize < sizeof(header) ||
            request.MaxEvents > (OutputSize - sizeof(header)) / sizeof(*records)) {
            return STATUS_BUFFER_TOO_SMALL;
        }
        if (NextSequence == (~0ULL)) {
            return STATUS_INTEGER_OVERFLOW;
        }
        records = (EDR_PROCESS_EVENT *)((PUCHAR)Output + sizeof(header));
        header.ProtocolVersion = EDR_PROTOCOL_VERSION;
        header.HeaderSize = sizeof(header);
        header.EventRecordSize = sizeof(*records);
        header.EventCount = EdrQueueDequeue(records, request.MaxEvents);
        EdrQueueSnapshot(&stats);
        header.DroppedEventCount = stats.Dropped;
        header.BatchSequenceNumber = NextSequence++;
        RtlCopyMemory(Output, &header, sizeof(header));
        *Written = sizeof(header) + (SIZE_T)header.EventCount * sizeof(*records);
    }
    return STATUS_SUCCESS;
}
