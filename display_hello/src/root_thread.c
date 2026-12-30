/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <ulmk/microkernel.h>
#include <ulmk/screen.h>
#include "board_console.h"

#define RGB565_BLUE	0x001Fu

void ulmk_root_thread(const ulmk_boot_info_t *info)
{
	ulmk_dev_t screen;
	ulmk_screen_buffers_t buffers;
	uint16_t *pixels;
	uint32_t i;
	int rc;

	if (ulmk_device_manager_init(info) != ULMK_OK) {
		ulmk_thread_exit();
	}
	board_console_puts("display_hello (ulmk_apps)\r\n");
	rc = ulmk_device_open("/dev/screen0", &screen);
	if (rc == ULMK_OK) {
		rc = ulmk_screen_map(&screen, &buffers);
	}
	if (rc != ULMK_OK) {
		board_console_printf("display map failed err=%d\r\n", rc);
		ulmk_thread_exit();
	}

	if (ulmk_screen_back(&screen, &buffers, &pixels) != ULMK_OK) {
		board_console_puts("display back buffer unavailable\r\n");
		ulmk_thread_exit();
	}
	for (i = 0u; i < buffers.frame_bytes / sizeof(*pixels); i++) {
		pixels[i] = RGB565_BLUE;
	}
	if (ulmk_screen_present(&screen) != ULMK_OK) {
		board_console_puts("disp present failed\r\n");
		ulmk_thread_exit();
	}
	board_console_puts("display_hello: PASS\r\n");
	ulmk_thread_exit();
}
