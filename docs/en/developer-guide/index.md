# 4. What comes back in the reply?

[![Leia esta documentação em Português (Brasil)](../../assets/icons/pt-BR.svg)](../../pt-BR/developer-guide/index.md)

The console says `round 1`. Does that mean Pong received a 1? Try tracing
the value without running the program. You will find two different numbers:
one counts calls and the other travels in a message.

## Give both threads a meeting place

Start at the bottom of [ping_pong.c](../../../ping_pong/src/ping_pong.c).
The [public initializer](../../../ping_pong/include/ping_pong.h) creates
`g_ep` with `ulmk_ep_create()` before starting Pong, then Ping. Both use
`ULMK_PRIV_USER` and 1,024-byte stacks. Pong has priority 8, Ping 11;
smaller numbers have higher priority. What keeps them in step is the
request and reply, not their priorities.

`ULMK_PRIVATE` places `g_ep` and the initialization guard in the component's
memory domain. The guard records an attempt, not a successful start.
Private to the component does not mean private to a thread.
Both workers need the endpoint handle. Each can keep its own message on
its stack. Passing a handle also does not replace an access grant when one
is required; see how the [multi-CPU servers](../../../silicon/silicon_smp_ipc/src/root_thread.c)
create endpoints and grant clients access with `ulmk_ep_grant()`.

## Trace the first exchange

![Ping waits, calls Pong and blocks; Pong receives, waits and replies, allowing Ping to print](../../assets/diagrams/ping-pong.en.png)

[Draw.io source](../../assets/diagrams/ping-pong.en.drawio)

1. `pong_entry` waits in `ulmk_ep_recv(g_ep, &msg, &sender)`. A successful
   receive supplies both the request and the caller's thread ID.
2. In `ping_entry`, `seq` starts at zero. After sleeping, Ping sets
   `msg.label` to `PING_PONG_LABEL` (1) and assigns `seq++` to `words[0]`.
   The **old** value, 0, goes into the request. The local counter becomes 1.
3. `ulmk_ep_call(g_ep, &msg)` blocks Ping. Receiving the message is not
   enough to release it. Pong can sleep while the caller waits.
4. Pong copies the word into a reply and calls `ulmk_ep_reply(sender, &reply)`.
   The destination is the caller, not `g_ep`. On success the reply replaces
   Ping's `msg` in place. Ping prints **`seq`**, not `msg.words[0]`.

The line counts iterations. The demo does not check the call result or
verify the echo. A useful first extension is to make that distinction visible.

## Turn the echo into a checked protocol

Keep `sent` as a local `uint32_t` in `ping_entry`. Save the outgoing sequence
before incrementing it. Initialize the message, send it, and check the return
code **before** looking at the reply. On success, compare both the label and
`words[0]` with the expected values. Count a round only if both match.
Report the failing operation and stop the worker on a terminal error.

On the server, check receive before using `sender`, initialize the reply,
and define an error response for unknown labels. Silently discarding a
valid call leaves the caller waiting. Check reply errors too. If the caller
has a deadline, `ulmk_ep_call_timeout` takes a positive timeout in milliseconds;
handle `ULMK_ETIMEOUT` separately. A timeout does not prove that the server
never acted on the request.

**Exercise.** Change only Pong's returned word to `msg.words[0] + 1u`.
Predict the unmodified console output, then apply the check above. The
original counter would still advance. The checked version should reject
the very first reply. Restore the echo after the experiment.

## Follow a sleep, not a busy loop

At most one of these two workers requests a timed wait at a time. They can
both be blocked: while Pong sleeps, Ping is waiting for the reply. No loop
needs to read a clock until a deadline passes.

On the tutorial target, `board_timer_start` starts the kernel tick.
`board_timer_sleep_us` rounds the requested microseconds up to milliseconds
(minimum one) and calls `ulmk_sleep_ms`. The kernel converts to ticks,
allows an extra tick for a partial first interval and removes the sleeper
from the ready queue. A timing wheel groups pending expirations by tick.
Expiry makes the thread ready; when it actually runs depends on scheduling.
There is no dedicated timer server on this path.

Compare the [LVGL loop](../../../lvgl_benchmark/src/app_benchmark.c):
`lv_timer_handler()` runs due work and suggests the next delay. Zero means
run again; no pending timer or a delay above 10 ms becomes a 5 ms sleep.
The [clock callback](../../../lvgl_benchmark/src/port_tick.c) requests elapsed milliseconds from the root over IPC. Only the root reads
TIM2. The clock service must sample the 32-bit counter at least once per
wrap (about 17.9 seconds at 240 MHz). A clock request is not a sleep.

## Give your own component an entry point

Use [the registration](../../../ping_pong/CMakeLists.txt) as a pattern.
Give a new directory its own `CMakeLists.txt`, a unique `NAME`, `ENABLED OFF`,
`SOURCES` and any `INCLUDE_DIRS` or `REQUIRES`. Set `ROOT_THREAD` only if
the component provides `ulmk_root_thread`. From that thread start services,
check endpoint and thread creation, then block or exit. Handle both invalid
IDs and permission errors. Do not keep pointers to the root's stack.

Run `python3 tools/dev.py components list` from `ulmk/` on the host and
replace `ping_pong` in the [build commands](../getting-started/index.md)
with the new name. For an existing task-based application, first compare
the [FreeRTOS compatibility layer](../../../freertos/README.md).

Next: [Provide the services the application expects](../porting/index.md).
