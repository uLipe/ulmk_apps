/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <ulmk/microkernel.h>
#include <ulmk/input.h>
#include "board_console.h"

#define TOUCH_SAMPLE_MS	20u

void ulmk_root_thread(const ulmk_boot_info_t *info)
{
	ulmk_input_t input = {0};
	ulmk_input_event_t event;
	int rc;
	int state = -1;
	int last_state = -1;

	if (ulmk_device_manager_init(info) != ULMK_OK) {
		ulmk_thread_exit();
	}
	rc = ulmk_device_open("/dev/input0", &input.dev);
	if (rc != ULMK_OK) {
		board_console_printf("touch open err=%d\r\n", rc);
		ulmk_thread_exit();
	}
	board_console_puts("display_touch: ready\r\n");
	rc = ulmk_input_read(&input, &event);
	while (rc >= 0) {
		if (rc == 1 && event.type != ULMK_INPUT_SYNC) {
			if (event.type == ULMK_INPUT_KEY && event.code == ULMK_INPUT_KEY_TOUCH) {
				state = event.value;
			}
			rc = ulmk_input_read(&input, &event);
			continue;
		}
		if (state != last_state) {
			last_state = state;
			board_console_puts(state ? "press\r\n" : "release\r\n");
		}
		if (!state) {
			rc = ulmk_input_wait(&input, &event, 0u);
			if (rc != ULMK_ESRCH) {
				continue;
			}
			/* A short contact may already be gone after wakeup. */
		} else {
			rc = ulmk_sleep_ms(TOUCH_SAMPLE_MS);
			if (rc != ULMK_OK) {
				break;
			}
		}
		rc = ulmk_input_read(&input, &event);
	}
	board_console_printf("touch sample err=%d\r\n", rc);
	ulmk_thread_exit();
}
