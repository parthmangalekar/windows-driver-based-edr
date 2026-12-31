# Phase 3.2 — Bounded kernel event queue

[EventQueue.c](../driver/EventQueue.c) owns one FIFO per driver lifetime.
The default 1,024 slots occupy 565,248 bytes (138 pages of 4 KiB).
The x64 static control block is 96 bytes including the lock, pointer,
72-byte statistics snapshot, head and stop flag. Both sizes are asserted.
Total explicit storage is 565,344 bytes excluding system pool bookkeeping,
code and transient caller buffers. ExAllocatePool2 requests zeroed nonpaged
NX storage with tag Edrq (source literal 'qrdE'). No callback allocates.

## Lifetime and synchronization

All entry points require PASSIVE_LEVEL. Start initializes the ring before
registration, including notifications delivered during registration. A
failed allocation prevents registration. Failed registration frees storage.
The lifetime owner serializes initialization, shutdown and cleanup. Stop
consumers before teardown. Remove callbacks with no lock held and wait for
successful rundown before shutdown. On removal error keep the ring intact.
The void unload callback cannot prevent image unload. Treat this as a
release blocker even though the storage has not been freed.

All published state, including create and exit counts, uses one KSPIN_LOCK.
Code, input, output and storage must be resident through the DISPATCH_LEVEL
critical section. Build events before acquiring the lock. Never log, allocate,
wait or call a consumer while holding it. Each acquisition copies at most
one 552-byte record or a small snapshot. FIFO order is lock acquisition
order. A single serialized reader can observe new arrivals between copies.
The caller owns the output and supplies capacity in records. Each dequeue
is bounded by both that capacity and one ring. No stack batch is needed.

Before saturation, produced = creations + terminations = enqueued + dropped.
Enqueued = dequeued + depth while running. A full queue counts the newest
event as dropped without disturbing older records. No producer waits for
space. All cumulative counts saturate at the unsigned 64-bit maximum.
High water is the maximum depth. Shutdown moves remaining depth to discarded
once. Then enqueued = dequeued + depth + discarded. Shutdown discards are
separate from overflow. Final diagnostics precede the single pool free.

## Verification

The Python suite runs the production ring with a static pool substitute and
a user-mode interlocked lock. It checks complete record copies and per-writer
order with four producers and one reader. Scheduling, kernel lock latency,
pool accounting and actual callback rundown remain pending Phase 3.7.
