/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <ulmk/microkernel.h>
#include <display.h>
#include "board_console.h"
#include "board_services.h"

#define RGB565_BLUE	0x001Fu

void ulmk_root_thread(const ulmk_boot_info_t *info)
{
	uint16_t *pixels;
	uint32_t i;

	if (board_panel_init(info, BOARD_PANEL_DISPLAY) != ULMK_OK) {
		ulmk_thread_exit();
	}
	board_console_puts("display_hello (ulmk_apps)\r\n");
	if (!display_fb_base()) {
		board_console_puts("display map failed\r\n");
		ulmk_thread_exit();
	}

	/* LTDC starts on buffer 0. */
	pixels = display_fb(1u);
	if (!pixels) {
		board_console_puts("display back buffer unavailable\r\n");
		ulmk_thread_exit();
	}
	for (i = 0u; i < DISPLAY_W * DISPLAY_H; i++) {
		pixels[i] = RGB565_BLUE;
	}
	if (display_present(pixels) != ULMK_OK) {
		board_console_puts("disp present failed\r\n");
		ulmk_thread_exit();
	}
	board_console_puts("display_hello: PASS\r\n");
	ulmk_thread_exit();
}
