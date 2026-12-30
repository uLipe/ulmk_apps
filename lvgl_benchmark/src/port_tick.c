/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <lvgl.h>
#include <ulmk/microkernel.h>
#include "board_config.h"
#include "board_console.h"
#include "board_timer.h"
#include "port_tick.h"

#define TICKS_PER_MS	(ULMK_BOARD_FSTM_HZ / 1000u)

static ulmk_ep_t clock_ep;

int port_tick_create(void)
{
	clock_ep = ulmk_ep_create();
	return clock_ep == ULMK_EP_INVALID ? ULMK_ENOMEM : ULMK_OK;
}

/* Only root maps TIM2. Sample more often than its 32-bit wrap (~18 s). */
void port_tick_serve(void)
{
	ulmk_msg_t msg;
	ulmk_tid_t sender;
	uint32_t base = board_timer_now_ticks();
	uint32_t ms = 0u;
	uint32_t elapsed;

	while (ulmk_ep_recv(clock_ep, &msg, &sender) == ULMK_OK) {
		elapsed = (board_timer_now_ticks() - base) / TICKS_PER_MS;
		base += elapsed * TICKS_PER_MS;
		ms += elapsed;
		msg.words[0] = ms;
		if (ulmk_ep_reply(sender, &msg) != ULMK_OK) {
			break;
		}
	}
	board_console_puts("lvgl: clock service failed\r\n");
}

static uint32_t tick_get_cb(void)
{
	ulmk_msg_t msg = {0};

	if (ulmk_ep_call(clock_ep, &msg) != ULMK_OK) {
		board_console_puts("lvgl: clock read failed\r\n");
		ulmk_thread_exit();
	}
	return msg.words[0];
}

void port_tick_init(void)
{
	lv_tick_set_cb(tick_get_cb);
}

uint32_t ulmk_lvgl_idle_percent(void)
{
	/*
	 * Kernel has no CPU-load accounting yet.  Stub keeps sysmon happy;
	 * FPS / render / flush / mem monitors still work.
	 */
	return 100u;
}
