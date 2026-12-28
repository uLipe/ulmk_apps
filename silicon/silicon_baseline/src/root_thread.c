/* SPDX-License-Identifier: MIT */
/*
 * silicon_baseline — minimal TC275 HIL root thread (console + hello only).
 *
 * Skips board_timer and ping_pong so silicon bring-up can validate:
 *   ulmk_root_thread → board_console_start → hello IPC print
 */

#include <stdint.h>
#include <ulmk/microkernel.h>

ulmk_tid_t board_console_start(const ulmk_boot_info_t *info);
void board_console_puts(const char *s);
void ulmk_board_hil_mark(uint32_t n);

static void hello_entry(void *arg)
{
	(void)arg;

	ulmk_board_hil_mark(5u);
	board_console_puts("ulmk: hello from userspace - hello world!\n");
	board_console_puts("SILICON_BASELINE: PASS\n");
	ulmk_thread_exit();
}

void ulmk_root_thread(const ulmk_boot_info_t *info)
{
	ulmk_thread_attr_t attr = {0};
	ulmk_tid_t         tid;

	ulmk_board_hil_mark(1u);
	tid = board_console_start(info);
	if (tid == ULMK_TID_INVALID || (int32_t)tid == ULMK_EPERM) {
		ulmk_board_hil_mark(0xDEADu);
		ulmk_thread_exit();
	}
	ulmk_board_hil_mark(2u);

	board_console_puts("SILICON_BASELINE: begin\n");
	board_console_puts("> console\n");
	board_console_puts("> spawn_hello\n");

	attr.name       = "hello";
	attr.entry      = hello_entry;
	attr.arg        = NULL;
	attr.priority   = 10u;
	attr.stack_size = 2048u;
	attr.privilege  = ULMK_PRIV_USER;

	attr.cpu = 0u;
	tid = ulmk_thread_create(&attr);
	if (tid == ULMK_TID_INVALID || (int32_t)tid == ULMK_EPERM) {
		board_console_puts("SILICON_BASELINE: FAIL spawn\n");
	}
	ulmk_thread_exit();
}
