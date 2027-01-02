# Phase 3.1 — Shared event protocol

[EdrProtocol.h](../shared/EdrProtocol.h) defines the version 1 Windows x64
layout for kernel C and user-mode C/C++. Include it directly for records.
The driver-private [ProcessEvent.h](../driver/ProcessEvent.h) adds the event
constructor. The [bounded queue](queue.md) stores complete records.

All offsets and sizes below are bytes. Integers use little-endian order.
Use the default Windows x64 packing. Both structures require 8-byte
alignment. The header checks all field offsets, both sizes and both
alignments at compile time. There are no pointer-sized fields, handles,
implicit gaps or trailing padding. Copy unaligned input into aligned locals.

## EDR_TELEMETRY_BATCH_HEADER

| Offset | Bytes | Field | Type | Meaning |
| ---: | ---: | --- | --- | --- |
| 0 | 2 | ProtocolVersion | UINT16 | 1 |
| 2 | 2 | HeaderSize | UINT16 | 32 |
| 4 | 4 | EventRecordSize | UINT32 | 552 |
| 8 | 8 | EventCount | UINT64 | Number of records following this header |
| 16 | 8 | DroppedEventCount | UINT64 | Cumulative events lost in this stream through this batch |
| 24 | 8 | BatchSequenceNumber | UINT64 | Zero-based batch index within this stream |

These counter rules define the contract for a future producer. Start a
stream with zero drops and sequence zero. Advance the sequence once per
batch, including empty batches. Saturate the drop counter at UINT64_MAX.
Start a new stream before sequence wrap. A future transport must identify
stream boundaries. Compare counters only within one stream. Sequence gaps
indicate missing batches and do not quantify individual dropped events.
Only EventCount contributes to the buffer length.

## EDR_PROCESS_EVENT

The original version 1 layout is unchanged. Each record occupies 552 bytes.

| Offset | Bytes | Field | Type | Meaning |
| ---: | ---: | --- | --- | --- |
| 0 | 2 | Version | UINT16 | 1 |
| 2 | 2 | Type | UINT16 | 1 creation attempt, 2 termination |
| 4 | 2 | Flags | UINT16 | Bit 0 parent present, bit 1 image truncated, bit 2 exact image |
| 6 | 2 | ImageLengthBytes | UINT16 | Even byte count from 0 to 520 inclusive |
| 8 | 8 | ProcessId | UINT64 | Numeric PID |
| 16 | 8 | ParentProcessId | UINT64 | Numeric parent PID or zero when absent |
| 24 | 8 | TimestampUtc100ns | INT64 | Observation time in 100 ns units since 1601-01-01 UTC |
| 32 | 520 | ImageName | UINT16[260] | Counted UTF-16LE code units with unused storage zeroed |

Parent presence must agree with a nonzero parent PID. Terminations have
zero flags, parent, length and image storage. Reject unknown bits and types.
Exact and truncated are mutually exclusive and require a nonempty image.
Neither flag is required for a partial source name. Process IDs can be reused
and timestamps can move backward.

Read exactly ImageLengthBytes bytes. Embedded NULs are data and a terminator
is optional outside the counted prefix when space remains. Reject unpaired
surrogates. A producer shortening a name must omit a pair that straddles
the limit. See [constructor behavior](phase-2.md#constructing-an-event).
Windows C++ readers should handle the unsigned 16-bit array as code units,
without assuming it is a native wchar_t string.

## Validate before decoding

1. Require at least 32 bytes before copying the header. Accept only
   protocol 1, header size 32 and record size 552.
2. Subtract 32 from the actual byte length. Require the remainder to be
   divisible by 552 and its quotient to equal the full 64-bit EventCount.
   This rejects truncation, trailing data and overflow without multiplying
   an untrusted count or narrowing it to a smaller type.
3. An empty batch is exactly 32 bytes. One event takes 584 bytes and two
   take 1,136. Before allocating a buffer from a proposed count, require
   count <= (SIZE_MAX - 32) / 552 and enforce the transport's resource limit.
4. Validate every record version and metadata before accepting a batch.
   Reject the entire batch on any malformed record. Increment the affected
   version for changes in layout or semantics. Version 1 readers reject
   unknown versions even if the lengths look familiar.

[Protocol tests](../tests/test_protocol.py) compile a [test reader](../tests/ProtocolHarness.c)
as C and C++ and pass independent binary fixtures to both. Run the
[full user-mode suite](../README.md#test-process-monitoring) to include the
driver constructor's byte comparisons and simulated lifecycle checks.

## Phase 3.3 — Polling interface

[EdrIoctl.h](../shared/EdrIoctl.h) extends the interface without changing
either v1 layout. Use the Windows SDK headers windows.h and winioctl.h
first in user mode. Open \\.\Global\EdrTelemetry with GENERIC_READ.
The global DOS link \DosDevices\Global\EdrTelemetry targets
\Device\EdrTelemetry. Vendor type 0x8000 uses METHOD_BUFFERED and
FILE_READ_ACCESS for every operation.

| Operation | Function | Code | Output |
| --- | --- | --- | --- |
| INFO | 0x800 | 0x80006000 | 24 bytes |
| READ | 0x801 | 0x80006004 | 32 through 35,360 bytes |
| STATS | 0x802 | 0x80006008 | 80 bytes |

Every request is exactly 8 bytes, aligned to 4. Send version 1 and size 8
as two UINT16s, then a UINT32 record limit. Use zero for INFO and STATS.
READ requires 1–64 and output capacity for the entire requested limit,
even when empty. Only a complete initialized prefix is returned. Invalid
requests, unsupported codes and undersized outputs return zero bytes
without consuming records. The handler copies the request before writing
the shared system buffer. No blocking read, user pointers or pending work.

INFO (alignment 4) starts with UINT16 version and size, then five UINT32
values at offsets 4, 8, 12, 16, 20 for batch header bytes, record bytes,
maximum events, statistics bytes and capacity. STATS (alignment 8) starts
with UINT16 version and size, then UINT32 capacity, depth and peak at
4, 8, 12. Eight UINT64 fields at 16 through 72 in order give produced,
enqueued, dequeued, dropped, shutdown discards, creations, terminations
and next sequence. See [accounting](queue.md). No address fields exist.

Successful READs advance the sequence even when empty. The post-dequeue
snapshot includes concurrent drops up to that instant. UINT64_MAX as
next sequence rejects further reads with STATUS_INTEGER_OVERFLOW. Only a
fresh driver load resets state. Reopening preserves queue, counters and
sequence. V1 has no unique stream ID. Treat the first sample after opening
as a baseline. A failed client write cannot undo a destructive read.

## Control device security and lifetime

The [KMDF device](../driver/Control.c) sets a protected DACL granting
generic read to LocalSystem and built-in administrators only, uses
FILE_DEVICE_SECURE_OPEN and rejects child names and opens lacking
FILE_READ_DATA. One exclusive file object can be open. Duplicated handles
share it. A sequential default queue serializes requests even in that case.
Only external device-control requests are handled. Missing operations fail.
The passive non-power-managed queue never calls untrusted code. A privileged
caller can still request a large I/O manager buffer before dispatch.

After framework startup, prepare a named device, queue and link. Free
unconsumed initialization state on failure. Delete the unpublished device
and its children if queue, link, ring or registration fails. Publish with
WdfControlFinishInitializing only after successful registration. Open handles
can prevent unload. Close them first. At unload purge requests synchronously
outside locks, then drain callbacks and release ring storage. For this
[non-PnP-only design](https://learn.microsoft.com/windows-hardware/drivers/wdf/using-control-device-objects)
KMDF deletes the control device after unload returns. No synchronous purge
is called from its own request callback. Access checks, handle lifetime
and failure rollback in KMDF require Phase 3.7 runtime verification.
