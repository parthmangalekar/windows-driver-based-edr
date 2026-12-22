#include "ProcessEvent.h"

// PASSIVE_LEVEL. Validate the retained prefix before writing any image data.
// A high surrogate at the cut needs one extra source unit to verify its pair.
static VOID
EdrCopyProcessImage(
    EDR_PROCESS_EVENT *Event,
    const UNICODE_STRING *Image,
    BOOLEAN FileOpenNameAvailable
    )
{
    ULONG units;
    ULONG count = 0;

    if (Image == NULL || Image->Buffer == NULL || Image->Length == 0 ||
        Image->Length > Image->MaximumLength || Image->Length % sizeof(WCHAR) != 0) {
        return;
    }

    units = Image->Length / sizeof(WCHAR);
    while (count < units && count < EDR_PROCESS_IMAGE_CAPACITY) {
        WCHAR ch = Image->Buffer[count];

        if (ch >= 0xd800 && ch <= 0xdbff) {
            if (count + 1 >= units || Image->Buffer[count + 1] < 0xdc00 ||
                Image->Buffer[count + 1] > 0xdfff) {
                return;
            }
            if (count + 1 == EDR_PROCESS_IMAGE_CAPACITY) {
                break;
            }
            count += 2;
        } else if (ch >= 0xdc00 && ch <= 0xdfff) {
            return;
        } else {
            ++count;
        }
    }

    Event->ImageLengthBytes = (UINT16)(count * sizeof(WCHAR));
    RtlCopyMemory(Event->ImageName, Image->Buffer, Event->ImageLengthBytes);
    if (count < units) {
        Event->Flags |= EDR_PROCESS_IMAGE_TRUNCATED;
    } else if (FileOpenNameAvailable) {
        Event->Flags |= EDR_PROCESS_IMAGE_EXACT;
    }
}

BOOLEAN
EdrBuildProcessEvent(
    EDR_PROCESS_EVENT *Event,
    UINT16 Type,
    UINT64 ProcessId,
    INT64 TimestampUtc100ns,
    UINT64 ParentProcessId,
    const UNICODE_STRING *Image,
    BOOLEAN FileOpenNameAvailable
    )
{
    if (Event == NULL) {
        return FALSE;
    }
    RtlZeroMemory(Event, sizeof(*Event));
    if (Type != EDR_PROCESS_CREATE && Type != EDR_PROCESS_TERMINATE) {
        return FALSE;
    }

    Event->Version = EDR_PROCESS_EVENT_VERSION;
    Event->Type = Type;
    Event->ProcessId = ProcessId;
    Event->TimestampUtc100ns = TimestampUtc100ns;
    if (Type == EDR_PROCESS_CREATE) {
        if (ParentProcessId != 0) {
            Event->ParentProcessId = ParentProcessId;
            Event->Flags |= EDR_PROCESS_HAS_PARENT;
        }
        EdrCopyProcessImage(Event, Image, FileOpenNameAvailable);
    }
    return TRUE;
}
