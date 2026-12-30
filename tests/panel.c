/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <display.h>
#include <gpio.h>
#include <i2c.h>
#include <i2c/_protocol.h>
#include <input/_protocol.h>
#include <pinmux.h>
#include <pwm.h>
#include <pwm/_protocol.h>
#include <screen/_protocol.h>
#include <touch.h>
#include <src/display/lv_display_private.h>
#include <src/indev/lv_indev_private.h>
#include "board_console.h"
#include "board_leds.h"
#include "board_services.h"
#include "board_timer.h"
#include "../lvgl_benchmark/src/port_disp.h"
#include "../lvgl_benchmark/src/port_indev.h"

extern const ulmk_boot_resource_t ulmk_board_resources[];

enum stage {
	CONSOLE = 1, CLOCK, PADS, BUS, PROBE, TOUCH, DISPLAY, ON, PWM, CONFIG, ENABLE,
	GPIO_START, LEDS,
};

static enum stage fail;
static uint32_t started;
static bool managed;
static jmp_buf done;
static int mapped;
static int map_error;
static unsigned reads;
static unsigned replies;
static ulmk_thread_attr_t worker;
ulmk_ep_t g_pwm_ep = 1u;
ulmk_ep_t g_i2c_eps[I2C_CONTROLLERS] = { 2u };
ulmk_ep_t g_touch_ep = 3u;
static lv_indev_t pointer;
static lv_display_t display;
static int info_error;
static unsigned polls;
static int sample;
static uint16_t sample_x = 1023u;
static uint16_t sample_y = 599u;

static int step(enum stage stage)
{
	uint32_t bit = 1u << stage;

	assert(!(started & bit));
	if (stage == GPIO_START) {
		assert(started == (2u << PADS) - 2u);
	} else if (managed && stage == PWM) {
		/* The device graph starts PWM before SCREEN, unlike board_panel_init. */
		assert(started & (1u << LEDS));
	} else if (managed && stage == DISPLAY) {
		assert(started & (1u << PWM));
	} else if (managed && stage == CONFIG) {
		assert(started & (1u << ON));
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

ulmk_ep_t touch_ep(void)
{
	return g_touch_ep;
}

ulmk_tid_t display_init(uint8_t n)
{
	assert(!n && (started & (1u << PADS)));
	return step(DISPLAY) == ULMK_OK;
}

ulmk_ep_t display_ep(void)
{
	return 4u;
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
	assert((started & (1u << CONSOLE)) && fail != CONSOLE);
}

uint32_t board_timer_now_ticks(void)
{
	/* Two half-ms samples straddle the TIM2 wrap. */
	return UINT32_MAX - 10u + reads++ * (ULMK_BOARD_FSTM_HZ / 2000u);
}

lv_indev_t *lv_indev_create(void)
{
	assert(!info_error);
	return &pointer;
}

void lv_indev_set_type(lv_indev_t *indev, lv_indev_type_t type)
{
	assert(indev == &pointer && type == LV_INDEV_TYPE_POINTER);
	indev->type = type;
}

void lv_indev_set_read_cb(lv_indev_t *indev, lv_indev_read_cb_t cb)
{
	assert(indev == &pointer && cb);
	indev->read_cb = cb;
}

void lv_indev_set_display(lv_indev_t *indev, lv_display_t *disp)
{
	assert(indev == &pointer && disp == &display);
	indev->disp = disp;
}

void app_benchmark_run(void)
{
	assert(mapped == 1 && !map_error);
	longjmp(done, 2);
}

static int panel_call(ulmk_ep_t ep, ulmk_msg_t *msg)
{
	if (ep == display_ep()) {
		const ulmk_screen_info_t info = {
			.width = DISPLAY_W, .height = DISPLAY_H,
			.format = ULMK_SCREEN_RGB565,
			.caps = ULMK_SCREEN_CAP_DIRECT | ULMK_SCREEN_CAP_VSYNC,
		};

		assert(msg->label == SCREEN_INFO);
		screen_pack_info(msg, &info, ULMK_BOARD_SDRAM_BASE, DISPLAY_FB_MAP_SIZE);
		return ULMK_OK;
	}
	assert(ep == g_touch_ep);
	switch (msg->label) {
	case INPUT_MSG_INFO:
		input_pack_info(msg, ULMK_BOARD_DISPLAY_W, ULMK_BOARD_DISPLAY_H);
		return info_error;
	case INPUT_MSG_WAIT:
		assert(input_timeout(msg) == 1000u);
		break;
	case INPUT_MSG_POLL:
		polls++;
		break;
	case INPUT_MSG_READ:
		break;
	default:
		assert(0);
	}
	input_pack_pointer(msg, sample, sample_x, sample_y);
	return ULMK_OK;
}

uint32_t mock_syscall(uint32_t nr, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
	switch (nr) {
	case ULMK_SYS_EP_CALL:
		return panel_call(a, (ulmk_msg_t *)b);
	case ULMK_SYS_MMAP:
		assert(!mapped && a == ULMK_BOARD_SDRAM_BASE && b == DISPLAY_FB_MAP_SIZE);
		assert(c == (ULMK_PERM_READ | ULMK_PERM_WRITE) && d == ULMK_MMAP_SHARED);
		mapped++;
		return map_error ? (uint32_t)ULMK_ENOMEM : (uint32_t)a;
	case ULMK_SYS_EP_CREATE:
		assert(started == (2u << LEDS) - 2u);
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

static void bsp_touch(void)
{
	uint16_t x = 9u;
	uint16_t y = 7u;

	sample = ULMK_ETIMEOUT;
	assert(touch_wait(0u, 1000u) == ULMK_ETIMEOUT);
	assert(touch_read_xy(0u, &x, &y) == ULMK_ETIMEOUT && x == 9u && y == 7u);
	assert(touch_poll(0u, &x, &y) == ULMK_ETIMEOUT && x == 9u && y == 7u);
	assert(touch_poll(1u, &x, &y) == ULMK_EINVAL);
	sample = ULMK_OK;
	assert(touch_poll(0u, &x, &y) == 0 && x == 9u && y == 7u);
	assert(touch_read_xy(0u, &x, &y) == ULMK_OK && x == 1023u && y == 599u);
	x = 9u;
	y = 7u;
	sample = 1;
	assert(touch_poll(0u, &x, &y) == 1 && x == 1023u && y == 599u);
}

static void input(void)
{
	lv_indev_data_t data = {0};

	info_error = ULMK_ESRCH;
	assert(!port_indev_init(&display));
	info_error = ULMK_OK;
	assert(port_indev_init(&display) == &pointer);
	assert(pointer.type == LV_INDEV_TYPE_POINTER && pointer.disp == &display);
	assert(pointer.read_cb);

	polls = 0u;
	sample = 1;
	pointer.read_cb(&pointer, &data);
	assert(data.state == LV_INDEV_STATE_PRESSED);
	assert(data.point.x == 1023 && data.point.y == 599);
	/* No new events for an unchanged contact; LVGL still needs the last point. */
	data = (lv_indev_data_t){0};
	pointer.read_cb(&pointer, &data);
	assert(data.state == LV_INDEV_STATE_PRESSED);
	assert(data.point.x == 1023 && data.point.y == 599);
	sample_x = 123u;
	sample_y = 45u;
	pointer.read_cb(&pointer, &data);
	assert(data.state == LV_INDEV_STATE_PRESSED);
	assert(data.point.x == 123 && data.point.y == 45);
	sample = ULMK_ESRCH;
	pointer.read_cb(&pointer, &data);
	assert(data.state == LV_INDEV_STATE_PRESSED);
	assert(data.point.x == 123 && data.point.y == 45);
	sample = 0;
	sample_x = 0u;
	sample_y = 0u;
	pointer.read_cb(&pointer, &data);
	assert(data.state == LV_INDEV_STATE_RELEASED);
	assert(data.point.x == 123 && data.point.y == 45);
	assert(polls == 5u);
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
	ulmk_boot_info_t info = { .resources = ulmk_board_resources };

	bsp_touch();
	composition(&info);
	assert(port_disp_map() == ULMK_ESRCH && !mapped);
	assert(!port_indev_init(&display));
	managed = true;
	info.resource_mask = ULMK_RESOURCE_MASK;
	switch (setjmp(done)) {
	case 0:
		ulmk_root_thread(&info);
		assert(0);
	case 1:
		assert(started == (2u << LEDS) - 2u && !mapped);
		worker.entry(worker.arg);
		assert(0);
	case 2:
		input();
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
