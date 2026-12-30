/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <ulmk/microkernel.h>
#include <touch.h>
#include "board_console.h"
#include "board_services.h"

#define TOUCH_SAMPLE_MS	20u

void ulmk_root_thread(const ulmk_boot_info_t *info)
{
	uint16_t x;
	uint16_t y;
	int rc;
	int last_state = -1;

	if (board_panel_init(info, BOARD_PANEL_TOUCH) != ULMK_OK) {
		ulmk_thread_exit();
	}
	board_console_puts("display_touch: ready\r\n");
	for (;;) {
		rc = touch_poll(0u, &x, &y);
		if (rc < 0) {
			break;
		}
		if (rc != last_state) {
			last_state = rc;
			board_console_puts(rc ? "press\r\n" : "release\r\n");
		}
		/* EXTI only reports falling edges, not the release. */
		rc = last_state ? ulmk_sleep_ms(TOUCH_SAMPLE_MS) : touch_wait(0u, 0u);
		if (rc != ULMK_OK) {
			break;
		}
	}
	board_console_printf("touch sample err=%d\r\n", rc);
	ulmk_thread_exit();
}
