/* SPDX-License-Identifier: MIT */
#include <ulmk/microkernel.h>
#include <ulmk/resources.h>
#include <ulmk_device.h>
#include "board_console.h"
#include "app_benchmark.h"
#include "port_disp.h"
#include "port_tick.h"

/*
 * Kernel root stack is small.  Scrolling / opa_layered SW blend need a deep
 * stack — run the demo on a dedicated thread.
 */
#define LVGL_BENCH_STACK	(128u * 1024u)

/* doc:start draw */
static void lvgl_bench_thread(void *arg)
{
	(void)arg;
	board_console_puts("lvgl_bench running\r\n");
	/* Both buffers and the LVGL allocator live in this one window. */
	if (port_disp_map() != ULMK_OK) {
		board_console_puts("lvgl: SDRAM map failed\r\n");
		ulmk_thread_exit();
	}
	app_benchmark_run();
	ulmk_thread_exit();
}
/* doc:end draw */

void ulmk_root_thread(const ulmk_boot_info_t *info)
{
	ulmk_thread_attr_t attr;
	ulmk_tid_t tid;

	if (ulmk_device_manager_init(info) != ULMK_OK) {
		ulmk_thread_exit();
	}
	board_console_puts("\r\nlvgl benchmark boot\r\n");
	if (port_tick_create() != ULMK_OK) {
		board_console_puts("lvgl: clock init failed\r\n");
		ulmk_thread_exit();
	}

	/* doc:start spawn */
	attr = (ulmk_thread_attr_t){
		.name = "lvgl_bench",
		.entry = lvgl_bench_thread,
		.arg = NULL,
		.priority = 10u,
		.stack_size = LVGL_BENCH_STACK,
		.privilege = ULMK_PRIV_USER,
		.caps = ULMK_CAP_MAP_SHARED,
		.resource_mask = UINT64_C(1) << ULMK_RESOURCE_ID_SDRAM,
		.cpu = 0u,
	};
	tid = ulmk_thread_create(&attr);
	if (tid == ULMK_TID_INVALID) {
		board_console_puts("lvgl_bench spawn failed\r\n");
		ulmk_thread_exit();
	}
	/* doc:end spawn */
	board_console_puts("lvgl_bench spawned\r\n");
	port_tick_serve();
	ulmk_thread_exit();
}
