/* SPDX-License-Identifier: MIT */
/* CPU0 measures call/recv/reply. The last CPU supplies competing calls. */
#include <stdbool.h>
#include <stdint.h>
#include <ulmk/linker.h>
#include <ulmk/microkernel.h>
#include <ulmk_device.h>
#include <board_config.h>
#include <board_console.h>
#include <board_timer.h>

#define NCPU		ULMK_ARCH_NUM_CPU
#define LOAD_CPU	(NCPU - 1u)
#define BIT(cpu)	(1u << (cpu))
#define ALL_CPUS	(BIT(NCPU) - 1u)
#define FAILED		BIT(31)
#define REPLY		BIT(30)
#define MESH_ROUNDS	16u
#define WARMUP		8u
#define SAMPLES		128u
#define TOTAL		(WARMUP + SAMPLES)

/* Steps 1..N-1 rotate all destinations, starting with the ring. */
#define LOCAL_IDLE	NCPU
#define REMOTE_IDLE	(NCPU + 1u)
#define LOCAL_LOAD	(NCPU + 2u)
#define REMOTE_LOAD	(NCPU + 3u)

_Static_assert(NCPU >= 2 && NCPU <= 4, "requires 2..4 active CPUs");

static ULMK_PRIVATE ulmk_ep_t g_ep[NCPU];
static ULMK_PRIVATE ulmk_tid_t g_client[NCPU];
static ULMK_PRIVATE ulmk_notif_t g_go[NCPU];
static ULMK_PRIVATE ulmk_notif_t g_done;
static ULMK_PRIVATE uint32_t g_ticks[SAMPLES];
static ULMK_PRIVATE uint32_t g_background;

static void notify(uint32_t bits)
{
	if (ulmk_notif_signal(g_done, bits) != ULMK_OK) {
		ulmk_thread_exit();
	}
}

static bool collect(uint32_t pending)
{
	uint32_t bits;

	while (pending) {
		if (ulmk_notif_wait_timeout(g_done, pending | FAILED, &bits,
					    5000u) != ULMK_OK ||
		    !bits || (bits & FAILED)) {
			board_console_printf("ipc pending=%u\n", pending);
			return false;
		}
		pending &= ~bits;
	}
	return true;
}

static uint32_t destination(uint32_t src, uint32_t step)
{
	if (step < LOCAL_IDLE) {
		return (src + step) % NCPU;
	}
	return step == REMOTE_IDLE || step == REMOTE_LOAD ? 1u : 0u;
}

static bool serve(uint32_t dst, uint32_t step)
{
	ulmk_msg_t msg;
	ulmk_msg_t first;
	ulmk_tid_t sender;
	ulmk_tid_t held = ULMK_TID_INVALID;
	uint32_t goal = step < LOCAL_IDLE ? MESH_ROUNDS : TOTAL;
	uint32_t primary = step < LOCAL_IDLE ? (dst + NCPU - step) % NCPU : 0u;
	uint32_t seen[NCPU] = {0};
	uint32_t src;
	bool load = step >= LOCAL_LOAD;
	bool stop = false;

	while (!stop) {
		if (ulmk_ep_recv(g_ep[dst], &msg, &sender) != ULMK_OK) {
			return false;
		}
		src = msg.words[0];
		if (src >= NCPU || (src != primary && !(load && src == LOAD_CPU)) ||
		    sender != g_client[src] || msg.label != step ||
		    msg.words[1] != seen[src] ||
		    (!seen[src] && ulmk_cpu_id() != dst)) {
			return false;
		}
		seen[src]++;
		msg.label |= REPLY;
		msg.words[2] = dst;
		msg.words[3] = load ? seen[LOAD_CPU] : 0u;
		/*
		 * Force two outstanding calls on the first warmup only.
		 * Timed calls contend freely; stop the competitor by reply
		 * after serving the last measured request.
		 */
		if (load && (!seen[0] || !seen[LOAD_CPU])) {
			first = msg;
			held = sender;
			continue;
		}
		if (held != ULMK_TID_INVALID) {
			if (ulmk_ep_reply(held, &first) != ULMK_OK) {
				return false;
			}
			held = ULMK_TID_INVALID;
		}
		stop = seen[primary] == goal && (!load || src == LOAD_CPU);
		msg.words[4] = stop;
		if (ulmk_ep_reply(sender, &msg) != ULMK_OK) {
			return false;
		}
	}
	return true;
}

static void server(void *arg)
{
	uint32_t dst = (uintptr_t)arg;
	uint32_t step;
	uint32_t src;

	g_ep[dst] = ulmk_ep_create();
	if (g_ep[dst] == ULMK_EP_INVALID || ulmk_cpu_id() != dst) {
		goto fail;
	}
	for (src = 0u; src < NCPU; src++) {
		if (ulmk_ep_grant(g_ep[dst], g_client[src]) != ULMK_OK) {
			goto fail;
		}
	}
	notify(BIT(dst));
	for (step = 1u; step <= REMOTE_LOAD; step++) {
		if (step >= LOCAL_IDLE && destination(0u, step) != dst) {
			continue;
		}
		if (!serve(dst, step)) {
			goto fail;
		}
	}
	ulmk_thread_exit();
fail:
	notify(FAILED);
	ulmk_thread_exit();
}

static bool batch(uint32_t src, uint32_t step)
{
	uint32_t dst = destination(src, step);
	uint32_t rounds = step < LOCAL_IDLE ? MESH_ROUNDS : TOTAL;
	bool timed = step >= LOCAL_IDLE && src == 0u;
	bool background = step >= LOCAL_LOAD && src == LOAD_CPU;
	uint32_t start = 0u;
	uint32_t elapsed = 0u;
	uint32_t before = 0u;
	uint32_t i;
	int rc;

	for (i = 0u; i < (background ? TOTAL * 1024u : rounds); i++) {
		ulmk_msg_t msg = { .label = step, .words = { src, i } };

		if (timed) {
			start = board_timer_now_ticks();
		}
		rc = ulmk_ep_call(g_ep[dst], &msg);
		if (timed) {
			elapsed = board_timer_now_ticks() - start;
		}
		if (rc != ULMK_OK || msg.label != (step | REPLY) ||
		    msg.words[0] != src || msg.words[1] != i ||
		    msg.words[2] != dst) {
			return false;
		}
		/* The first reply releases the next hop, ending at CPU0. */
		if (step == 1u && !i && dst &&
		    ulmk_notif_signal(g_go[dst], BIT(step)) != ULMK_OK) {
			return false;
		}
		if (background && msg.words[4]) {
			return true;
		}
		if (timed && i == WARMUP - 1u) {
			before = msg.words[3];
		}
		if (timed && i >= WARMUP) {
			g_ticks[i - WARMUP] = elapsed;
			g_background = msg.words[3] - before;
		}
	}
	return !background;
}

static void client(void *arg)
{
	uint32_t src = (uintptr_t)arg;
	uint32_t step;
	uint32_t bits;

	for (step = 1u; step <= REMOTE_LOAD; step++) {
		if (step >= LOCAL_IDLE && src != 0u &&
		    !(step >= LOCAL_LOAD && src == LOAD_CPU)) {
			continue;
		}
		if (ulmk_notif_wait(g_go[src], BIT(step), &bits) != ULMK_OK ||
		    bits != BIT(step) || ulmk_cpu_id() != src ||
		    !batch(src, step) || ulmk_cpu_id() != src) {
			notify(FAILED);
			ulmk_thread_exit();
		}
		notify(BIT(src));
	}
	ulmk_thread_exit();
}

static ulmk_tid_t spawn(uint32_t cpu, void (*entry)(void *))
{
	bool clock_reader = entry == client && cpu == 0u;
	ulmk_thread_attr_t attr = {
		.name = entry == server ? "ipc_srv" : "ipc_cli",
		.entry = entry,
		.arg = (void *)(uintptr_t)cpu,
		.priority = 2u,
		.stack_size = 1536u,
		.privilege = clock_reader ? ULMK_PRIV_DRIVER : ULMK_PRIV_USER,
		.caps = clock_reader ? ULMK_CAP_INHERIT : ULMK_CAP_NONE,
		.cpu = (uint8_t)cpu,
	};

	return ulmk_thread_create(&attr);
}

static bool setup(void)
{
	uint32_t cpu;

	g_done = ulmk_notif_create();
	if (ulmk_cpu_id() != 0u || g_done == ULMK_NOTIF_INVALID) {
		return false;
	}
	for (cpu = 0u; cpu < NCPU; cpu++) {
		g_go[cpu] = ulmk_notif_create();
		if (g_go[cpu] == ULMK_NOTIF_INVALID) {
			return false;
		}
		g_client[cpu] = spawn(cpu, client);
		if (g_client[cpu] == ULMK_TID_INVALID) {
			return false;
		}
	}
	for (cpu = 0u; cpu < NCPU; cpu++) {
		if (spawn(cpu, server) == ULMK_TID_INVALID) {
			return false;
		}
	}
	return collect(ALL_CPUS);
}

static bool report(uint32_t step)
{
	uint32_t i;
	uint32_t j;
	uint32_t sample;

	for (i = 1u; i < SAMPLES; i++) {
		sample = g_ticks[i];
		for (j = i; j && g_ticks[j - 1u] > sample; j--) {
			g_ticks[j] = g_ticks[j - 1u];
		}
		g_ticks[j] = sample;
	}
	board_console_printf("ipc_ticks src=0 dst=%u load=%u n=%u bg=%u "
			     "min=%u p50=%u p99=%u max=%u\n",
			     destination(0u, step), (uint32_t)(step >= LOCAL_LOAD),
			     SAMPLES, g_background, g_ticks[0],
			     g_ticks[SAMPLES / 2u - 1u],
			     g_ticks[(SAMPLES * 99u - 1u) / 100u],
			     g_ticks[SAMPLES - 1u]);
	return g_ticks[0] != 0u && (step < LOCAL_LOAD || g_background != 0u);
}

void ulmk_root_thread(const ulmk_boot_info_t *info)
{
	uint32_t step = 0u;
	uint32_t cpu;
	uint32_t active;

	if (ulmk_device_manager_init(info) != ULMK_OK) {
		ulmk_thread_exit();
	}
	board_console_printf("SILICON_SMP_IPC: begin cpus=%u hz=%u warmup=%u\n",
			     (uint32_t)NCPU, ULMK_BOARD_FSTM_HZ, WARMUP);
	if (!setup()) {
		goto fail;
	}
	for (step = 1u; step <= REMOTE_LOAD; step++) {
		active = step < LOCAL_IDLE ? ALL_CPUS : BIT(0);
		if (step >= LOCAL_LOAD) {
			active |= BIT(LOAD_CPU);
		}
		for (cpu = 0u; cpu < (step == 1u ? 1u : NCPU); cpu++) {
			if ((active & BIT(cpu)) &&
			    ulmk_notif_signal(g_go[cpu], BIT(step)) != ULMK_OK) {
				goto fail;
			}
		}
		if (!collect(active)) {
			goto fail;
		}
		if (step == LOCAL_IDLE - 1u) {
			board_console_printf("ipc_mesh edges=%u rounds=%u ring=ok\n",
					     NCPU * (NCPU - 1u), MESH_ROUNDS);
		} else if (step >= LOCAL_IDLE && !report(step)) {
			goto fail;
		}
	}
	board_console_puts("SILICON_SMP_IPC: PASS\n");
	ulmk_thread_exit();
fail:
	board_console_printf("SILICON_SMP_IPC: FAIL step=%u\n", step);
	ulmk_thread_exit();
}
