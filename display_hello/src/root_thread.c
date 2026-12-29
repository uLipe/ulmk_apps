/* SPDX-License-Identifier: MIT */
/*
 * display_hello — board-agnostic smoke via ulmk_device_manager display class.
 */
#include <stdint.h>
#include <ulmk/microkernel.h>
#include <ulmk_device.h>
#include <ulmk_device_display.h>
#include "board_console.h"
#include "board_services.h"
#include "board_devices.h"
#include "board_timer.h"

#define RGB565_BLUE	0x001Fu

static void present_blue(ulmk_dev_t *disp)
{
	void *fb;
	uint16_t *pixels;
	uint32_t i;
	uint32_t width;
	uint32_t height;
	uint32_t stride;

	if (ulmk_disp_info(disp, &width, &height, NULL, &stride, NULL) != ULMK_OK) {
		board_console_puts("disp info failed\r\n");
		ulmk_thread_exit();
	}
	if (ulmk_disp_get_fb(disp, 0u, &fb) != ULMK_OK || !fb) {
		board_console_puts("disp get_fb failed\r\n");
		ulmk_thread_exit();
	}

	/* The smoke test assumes tightly packed RGB565 rows. */
	pixels = fb;
	for (i = 0u; i < width * height; i++) {
		pixels[i] = RGB565_BLUE;
	}
	if (ulmk_disp_write_present(disp, fb, NULL, 0u) != ULMK_OK) {
		board_console_puts("disp present failed\r\n");
		ulmk_thread_exit();
	}
}

void ulmk_root_thread(const ulmk_boot_info_t *info)
{
	ulmk_dev_t disp;

	board_services_init(info);
	board_console_puts("display_hello (ulmk_apps)\r\n");

	if (board_devices_register() != ULMK_OK) {
		board_console_puts("board_devices_register failed\r\n");
		ulmk_thread_exit();
	}
	if (ulmk_open("/dev/disp0", &disp) != ULMK_OK) {
		board_console_puts("open /dev/disp0 failed\r\n");
		ulmk_thread_exit();
	}
	if (ulmk_disp_on(&disp, 1) != ULMK_OK) {
		board_console_puts("disp on failed\r\n");
		ulmk_thread_exit();
	}

	present_blue(&disp);
	board_console_puts("display_hello: PASS\r\n");
	for (;;) {
		board_timer_sleep_us(1000000u);
	}
}
