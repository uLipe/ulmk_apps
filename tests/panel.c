/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <setjmp.h>
#include <stdint.h>
#include <display.h>
#include <gpio.h>
#include <i2c.h>
#include <pinmux.h>
#include <pwm.h>
#include <touch.h>
#include "board_console.h"
#include "board_leds.h"
#include "board_services.h"
#include "board_timer.h"
#include "touch_internal.h"
#include "../lvgl_benchmark/src/port_indev.c"

enum stage {
	CONSOLE = 1, CLOCK, PADS, BUS, PROBE, TOUCH, DISPLAY, ON, PWM, CONFIG, ENABLE,
	GPIO_START, LEDS,
};

static enum stage fail;
static uint32_t started;
static jmp_buf done;
static int mapped;
static int map_error;
static unsigned reads;
static unsigned replies;
static ulmk_thread_attr_t worker;
ulmk_ep_t g_touch_ep = 3u;
static int sample;

static int step(enum stage stage)
{
	uint32_t bit = 1u << stage;

	assert(!(started & bit));
	if (stage == GPIO_START) {
		assert(started == (2u << PADS) - 2u);
	} else if (stage != CONSOLE && stage != DISPLAY) {
		assert(started & (bit >> 1));
	}
	started |= bit;
	return fail == stage ? ULMK_EPERM : ULMK_OK;
}

ulmk_tid_t board_console_start(const ulmk_boot_info_t *info)
{
	assert(info);
	return step(CONSOLE) == ULMK_OK;
}

int board_timer_init(void)
{
	return step(CLOCK);
}

ulmk_tid_t pinmux_init(uint8_t n)
{
	assert(!n);
	return step(PADS) == ULMK_OK;
}

ulmk_tid_t gpio_init(uint8_t n)
{
	assert(!n);
	return step(GPIO_START) == ULMK_OK;
}

int board_leds_init(void)
{
	return step(LEDS);
}

ulmk_tid_t i2c_init(uint8_t n, uint32_t bitrate)
{
	assert(!n && bitrate == ULMK_BOARD_I2C_BITRATE_HZ);
	return step(BUS) == ULMK_OK;
}

int i2c_probe(uint8_t n, uint8_t address)
{
	assert(!n && address == ULMK_BOARD_TOUCH_ADDR7);
	return step(PROBE);
}

ulmk_tid_t touch_init(uint8_t n)
{
	assert(!n);
	return step(TOUCH) == ULMK_OK;
}

ulmk_tid_t display_init(uint8_t n)
{
	assert(!n && (started & (1u << PADS)));
	return step(DISPLAY) == ULMK_OK;
}

int display_on(int on)
{
	assert(on);
	return step(ON);
}

ulmk_tid_t pwm_init(uint8_t n)
{
	assert(!n);
	return step(PWM) == ULMK_OK;
}

int pwm_config(uint8_t n, uint32_t hz, uint32_t duty)
{
	assert(n == ULMK_BOARD_PWM_BACKLIGHT && hz == 1000u && duty == 800u);
	return step(CONFIG);
}

int pwm_enable(uint8_t n, int on)
{
	assert(n == ULMK_BOARD_PWM_BACKLIGHT && on);
	return step(ENABLE);
}

void board_console_puts(const char *s)
{
	(void)s;
}

void board_console_printf(const char *fmt, ...)
{
	(void)fmt;
	assert(sample < 0 || ((started & (1u << CONSOLE)) && fail != CONSOLE));
}

uint32_t board_timer_now_ticks(void)
{
	/* Two half-ms samples straddle the TIM2 wrap. */
	return UINT32_MAX - 10u + reads++ * (ULMK_BOARD_FSTM_HZ / 2000u);
}

void *display_fb_base(void)
{
	assert(!mapped);
	mapped++;
	return map_error ? NULL : (void *)(uintptr_t)ULMK_BOARD_SDRAM_BASE;
}

void app_benchmark_run(void)
{
	assert(mapped == 1 && !map_error);
	longjmp(done, 2);
}

uint32_t mock_syscall(uint32_t nr, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
	ulmk_msg_t *msg;

	(void)d;
	switch (nr) {
	case ULMK_SYS_EP_CALL:
		assert(a == g_touch_ep);
		msg = (ulmk_msg_t *)b;
		if (msg->label == TOUCH_MSG_WAIT) {
			assert(touch_timeout(msg) == 1000u);
		} else {
			assert(msg->label == TOUCH_MSG_POLL || msg->label == TOUCH_MSG_READ_XY);
		}
		touch_pack_reply(msg, sample, 1023u, 599u);
		return ULMK_OK;
	case ULMK_SYS_EP_CREATE:
		return 42u;
	case ULMK_SYS_THREAD_SPAWN:
		worker = *(const ulmk_thread_attr_t *)a;
		assert(worker.privilege == ULMK_PRIV_USER && worker.caps == ULMK_CAP_MAP_SHARED);
		assert(worker.resource_mask == (UINT64_C(1) << ULMK_RESOURCE_ID_SDRAM));
		return 77u;
	case ULMK_SYS_EP_RECV:
		assert(a == 42u);
		if (replies == 2u) {
			longjmp(done, 1);
		}
		*(ulmk_tid_t *)c = 77u;
		return ULMK_OK;
	case ULMK_SYS_EP_REPLY:
		assert(a == 77u && ((ulmk_msg_t *)b)->words[0] == replies);
		replies++;
		return ULMK_OK;
	case ULMK_SYS_EXIT:
		assert(map_error && mapped == 1);
		longjmp(done, 3);
	default:
		assert(0);
	}
}

static void input(void)
{
	lv_indev_data_t data = {0};
	uint16_t x = 9u;
	uint16_t y = 7u;

	sample = ULMK_ETIMEOUT;
	assert(touch_wait(0u, 1000u) == ULMK_ETIMEOUT);
	assert(touch_read_xy(0u, &x, &y) == ULMK_ETIMEOUT && x == 9u && y == 7u);
	assert(touch_poll(1u, &x, &y) == ULMK_EINVAL);
	sample = ULMK_OK;
	assert(touch_read_xy(0u, &x, &y) == ULMK_OK && x == 1023u && y == 599u);
	sample = 1;
	indev_read_cb(NULL, &data);
	assert(data.state == LV_INDEV_STATE_PRESSED);
	assert(data.point.x == 1023 && data.point.y == 599);
	sample = ULMK_ESRCH;
	indev_read_cb(NULL, &data);
	assert(data.state == LV_INDEV_STATE_PRESSED);
	sample = 0;
	indev_read_cb(NULL, &data);
	assert(data.state == LV_INDEV_STATE_RELEASED);
}

static void composition(ulmk_boot_info_t *info)
{
	uint32_t both = BOARD_PANEL_DISPLAY | BOARD_PANEL_TOUCH;

	fail = GPIO_START;
	assert(board_services_start(info) == ULMK_ENOMEM);
	assert(!(started & (1u << LEDS)));
	started = 0u;
	fail = LEDS;
	assert(board_services_start(info) == ULMK_EPERM);
	started = 0u;
	fail = 0;
	assert(board_services_start(info) == ULMK_OK);
	started = 0u;
	assert(board_panel_init(info, BOARD_PANEL_DISPLAY) == ULMK_ESRCH);
	started = 0u;
	assert(board_panel_init(info, BOARD_PANEL_TOUCH) == ULMK_OK);
	assert(started == (2u << TOUCH) - 2u);
	info->resource_mask = UINT64_C(1) << ULMK_RESOURCE_ID_SDRAM;
	started = 0u;
	assert(board_panel_init(info, BOARD_PANEL_DISPLAY) == ULMK_ESRCH);
	assert(started == (1u << CONSOLE));
	info->resource_mask |= UINT64_C(1) << ULMK_RESOURCE_ID_LTDC;
	started = 0u;
	assert(board_panel_init(info, BOARD_PANEL_DISPLAY) == ULMK_OK);
	assert(!(started & ((1u << BUS) | (1u << PROBE) | (1u << TOUCH))));
	assert(started & (1u << ENABLE));
	for (fail = CONSOLE; fail <= ENABLE; fail++) {
		started = 0u;
		assert(board_panel_init(info, both) != ULMK_OK);
		assert(started == (2u << fail) - 2u);
	}
	fail = 0;
	started = 0u;
}

int main(void)
{
	static const ulmk_boot_resource_t resources[] = {
		[ULMK_RESOURCE_ID_SDRAM] = {
			ULMK_BOARD_SDRAM_BASE, ULMK_BOARD_SDRAM_SIZE, ULMK_RESOURCE_SDRAM,
		},
		[ULMK_RESOURCE_ID_LTDC] = {
			ULMK_BOARD_LTDC_BASE, ULMK_BOARD_LTDC_MAP_SIZE, ULMK_RESOURCE_MMIO,
		},
	};
	ulmk_boot_info_t info = { .resources = resources };

	input();
	composition(&info);
	switch (setjmp(done)) {
	case 0:
		ulmk_root_thread(&info);
		assert(0);
	case 1:
		assert(started == (2u << ENABLE) - 2u && !mapped);
		worker.entry(worker.arg);
		assert(0);
	case 2:
		mapped = 0;
		map_error = 1;
		worker.entry(worker.arg);
		assert(0);
	case 3:
		return 0;
	default:
		assert(0);
	}
}
