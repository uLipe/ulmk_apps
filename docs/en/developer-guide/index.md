# 4. What comes back in the reply?

[![Leia esta documentação em Português (Brasil)](../../assets/icons/pt-BR.svg)](../../pt-BR/developer-guide/index.md)

The console says `round 1`. Does that mean Pong received a 1? Try tracing
the value without running the program. You will find two different numbers:
one counts calls and the other travels in a message.

## Give both threads a meeting place

`ping_pong_init` creates `g_ep` before starting Pong, then Ping. Both use
`ULMK_PRIV_USER` and 1,024-byte stacks. Pong has priority 8, Ping 11;
smaller numbers have higher priority. What keeps them in step is the
request and reply, not their priorities.

<!-- example: ping_pong/src/ping_pong.c#endpoint -->
```c
	if (g_init_attempted) {
		return ULMK_TID_INVALID;
	}
	g_init_attempted = 1;

	g_ep = ulmk_ep_create();
	if (g_ep == ULMK_EP_INVALID) {
		return ULMK_TID_INVALID;
	}
```

`ULMK_PRIVATE` places `g_ep` and the initialization guard in the component's
memory domain. The guard records an attempt, not a successful start.
Private to the component does not mean private to a thread.
Both workers need the endpoint handle. Each can keep its own message on
its stack. Passing a handle also does not replace an access grant when one
is required; a multi-CPU server uses `ulmk_ep_grant()` for that.

## Trace the first exchange

![Ping waits, calls Pong and blocks; Pong receives, waits and replies, allowing Ping to print](../../assets/diagrams/ping-pong.en.png)

[Draw.io source](../../assets/diagrams/ping-pong.en.drawio)

<!-- example: ping_pong/src/ping_pong.c#exchange -->
```c
static void pong_entry(void *arg)
{
	ulmk_msg_t msg;
	ulmk_msg_t reply;
	ulmk_tid_t sender;

	(void)arg;

	for (;;) {
		ulmk_ep_recv(g_ep, &msg, &sender);

		board_timer_sleep_us(PING_PERIOD_US);

		reply.label = PING_PONG_LABEL;
		reply.words[0] = msg.words[0];
		ulmk_ep_reply(sender, &reply);
	}
}

static void ping_entry(void *arg)
{
	ulmk_msg_t msg;
	uint32_t seq = 0u;

	(void)arg;

	for (;;) {
		board_timer_sleep_us(PING_PERIOD_US);
		msg.label = PING_PONG_LABEL;
		msg.words[0] = seq++;
		ulmk_ep_call(g_ep, &msg);

		/* Count iterations, not the zero-based sequence echoed by Pong. */
		print_round(seq);
		board_timer_sleep_us(PING_PERIOD_US);
	}
}
```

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

Compare the LVGL loop: `lv_timer_handler()` runs due work and suggests the
next delay. Zero means run again; no pending timer or a delay above 10 ms
becomes a 5 ms sleep. The clock callback requests elapsed milliseconds from
the root over IPC. Only the root reads TIM2. The clock service must sample
the 32-bit counter at least once per wrap (about 17.9 seconds at 240 MHz).
A clock request is not a sleep.

## Give your own component an entry point

Use this registration as a pattern:

<!-- example: ping_pong/CMakeLists.txt -->
```cmake
ulmk_component_register(
    NAME         ping_pong
    ENABLED      OFF
    SOURCES
        src/root_thread.c
        src/ping_pong.c
    INCLUDE_DIRS include
    ROOT_THREAD
)
```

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

## Reference

- [Ping and Pong](../../../ping_pong/src/ping_pong.c) · [Initializer](../../../ping_pong/include/ping_pong.h) · [Registration](../../../ping_pong/CMakeLists.txt)
- [SMP IPC servers](../../../silicon/silicon_smp_ipc/src/root_thread.c)
- [LVGL scenes](../../../lvgl_benchmark/src/app_benchmark.c) · [Clock](../../../lvgl_benchmark/src/port_tick.c)

