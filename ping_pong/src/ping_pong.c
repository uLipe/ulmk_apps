/* SPDX-License-Identifier: MIT */
/*
 * ping_pong — two-thread IPC round-trip demo.
 *
 * The synchronous hand-off keeps the two sleepers in step. Both can be
 * blocked: Ping waits for the reply while Pong sleeps.
 */

#include <stdint.h>
#include <ulmk/microkernel.h>
#include <ulmk/linker.h>
#include <ping_pong.h>

void board_console_putc(char c);
void board_console_puts(const char *s);
void board_timer_sleep_us(uint32_t us);

#define PING_PONG_LABEL		1u
#define PING_PRIO		11u
#define PONG_PRIO		8u
#define PING_STACK		1024u
#define PONG_STACK		1024u
/* doc:start period */
#define PING_PERIOD_US		1000000u
/* doc:end period */

static ULMK_PRIVATE ulmk_ep_t g_ep;
static ULMK_PRIVATE int g_init_attempted;

static void print_round(uint32_t round)
{
	char buf[11];
	int i = (int)sizeof(buf) - 1;

	board_console_puts("ping_pong: round ");
	buf[i] = '\0';
	do {
		buf[--i] = (char)('0' + (int)(round % 10u));
		round /= 10u;
	} while (round && i > 0);
	board_console_puts(&buf[i]);
	board_console_putc('\n');
}

/* doc:start exchange */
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
/* doc:end exchange */

ulmk_tid_t ping_pong_init(const ulmk_boot_info_t *info)
{
	ulmk_thread_attr_t attr = {0};
	ulmk_tid_t tid;

	(void)info;

	/* doc:start endpoint */
	if (g_init_attempted) {
		return ULMK_TID_INVALID;
	}
	g_init_attempted = 1;

	g_ep = ulmk_ep_create();
	if (g_ep == ULMK_EP_INVALID) {
		return ULMK_TID_INVALID;
	}
	/* doc:end endpoint */

	attr.name       = "pong";
	attr.entry      = pong_entry;
	attr.arg        = NULL;
	attr.priority   = PONG_PRIO;
	attr.stack_size = PONG_STACK;
	attr.privilege  = ULMK_PRIV_USER;
	tid = ulmk_thread_create(&attr);
	if (tid < 0) {
		return tid;
	}

	attr.name       = "ping";
	attr.entry      = ping_entry;
	attr.priority   = PING_PRIO;
	attr.stack_size = PING_STACK;
	return ulmk_thread_create(&attr);
}
