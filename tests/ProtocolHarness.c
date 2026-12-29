// Test-only reader. Compile this same file as user-mode C and C++.
#include "../shared/EdrProtocol.h"
#include <string.h>

static int ValidImage(const EDR_PROCESS_EVENT *event)
{
    size_t i = 0;
    size_t units = event->ImageLengthBytes / sizeof(UINT16);
    if (event->ImageLengthBytes % 2 || units > EDR_PROCESS_IMAGE_CAPACITY) {
        return 0;
    }
    while (i < units) {
        UINT16 ch = event->ImageName[i++];
        if (ch >= 0xd800 && ch <= 0xdbff) {
            if (i == units || event->ImageName[i] < 0xdc00 ||
                event->ImageName[i] > 0xdfff) {
                return 0;
            }
            ++i;
        } else if (ch >= 0xdc00 && ch <= 0xdfff) {
            return 0;
        }
    }
    for (; i < EDR_PROCESS_IMAGE_CAPACITY; ++i) {
        if (event->ImageName[i] != 0) {
            return 0;
        }
    }
    return 1;
}

static int ValidEvent(const EDR_PROCESS_EVENT *event)
{
    const unsigned imageFlags = EDR_PROCESS_IMAGE_TRUNCATED | EDR_PROCESS_IMAGE_EXACT;
    if (event->Version != EDR_PROCESS_EVENT_VERSION ||
        (event->Flags & ~(imageFlags | EDR_PROCESS_HAS_PARENT)) ||
        (event->Flags & imageFlags) == imageFlags ||
        ((event->Flags & imageFlags) && !event->ImageLengthBytes) ||
        ((event->Flags & EDR_PROCESS_HAS_PARENT) != 0) != (event->ParentProcessId != 0)) {
        return 0;
    }
    if (event->Type == EDR_PROCESS_TERMINATE) {
        if (event->Flags || event->ImageLengthBytes) {
            return 0;
        }
    } else if (event->Type != EDR_PROCESS_CREATE) {
        return 0;
    }
    return ValidImage(event);
}

#ifdef __cplusplus
extern "C"
#endif
__declspec(dllexport) int ValidBatch(const unsigned char *data, size_t length)
{
    EDR_TELEMETRY_BATCH_HEADER header;
    EDR_PROCESS_EVENT event;
    if (!data || length < sizeof(header)) {
        return 0;
    }
    memcpy(&header, data, sizeof(header));
    if (header.ProtocolVersion != EDR_PROTOCOL_VERSION ||
        header.HeaderSize != sizeof(header) ||
        header.EventRecordSize != sizeof(event)) {
        return 0;
    }
    // Bound the count by available complete records before any multiplication.
    length -= sizeof(header);
    if (length % sizeof(event) || header.EventCount != length / sizeof(event)) {
        return 0;
    }
    data += sizeof(header);
    while (length) {
        memcpy(&event, data, sizeof(event));
        if (!ValidEvent(&event)) {
            return 0;
        }
        data += sizeof(event);
        length -= sizeof(event);
    }
    return 1;
}
