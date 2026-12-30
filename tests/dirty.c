/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "server.c"
#include "../lvgl_benchmark/src/port_disp.c"

#define STRIDE	(DISPLAY_W * DISPLAY_BPP)

static lv_display_t display;
static bool last;
static unsigned ready;
static unsigned swaps;
static unsigned maps;
static unsigned cleaned;
static unsigned cleaned_at_swap;
static uintptr_t front;
static uintptr_t start[16];
static size_t bytes[16];
static int cache_error;
static int swap_error;
static int call_error;

int ulmk_device_open(const char *path, ulmk_dev_t *dev)
{
	assert(!strcmp(path, "/dev/screen0"));
	*dev = (ulmk_dev_t){
		.ep = display_ep(),
		.class = ULMK_DEV_CLASS_SCREEN,
		.flags = ULMK_DEV_F_PURE,
	};
	return ULMK_OK;
}

void display_hw_on(int on)
{
	assert(on == 1);
}

int display_hw_present(uint32_t addr)
{
	assert(cleaned > 0u);
	cleaned_at_swap = cleaned;
	swaps++;
	if (!swap_error) {
		front = addr;
	}
	return swap_error;
}

uint32_t mock_syscall(uint32_t nr, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
	ulmk_msg_t reply = {0};
	ulmk_msg_t *msg;
	int rc;

	switch (nr) {
	case ULMK_SYS_MMAP:
		assert(a == ULMK_BOARD_SDRAM_BASE && b == DISPLAY_FB_MAP_SIZE);
		assert(c == (ULMK_PERM_READ | ULMK_PERM_WRITE) && d == ULMK_MMAP_SHARED);
		maps++;
		return (uint32_t)a;
	case ULMK_SYS_DCACHE_CLEAN_INV:
		assert(cleaned < 16u);
		start[cleaned] = a;
		bytes[cleaned++] = b;
		return cache_error;
	case ULMK_SYS_EP_CALL:
		assert(a == g_display_ep);
		if (call_error) {
			return call_error;
		}
		msg = (ulmk_msg_t *)b;
		rc = dispatch(msg);
		display_pack_reply(&reply, rc, msg->label == DISPLAY_MSG_WRITE && !rc ? back : 0u);
		if (msg->label == DISPLAY_MSG_INFO && rc == ULMK_OK) {
			display_pack_info(&reply);
		}
		*msg = reply;
		return ULMK_OK;
	default:
		assert(0);
	}
}

uint32_t lv_tick_get(void)
{
	return 1u;
}

void board_console_puts(const char *s)
{
	(void)s;
	assert(0);
}

void board_console_printf(const char *fmt, ...)
{
	(void)fmt;
	assert(0);
}

bool lv_display_flush_is_last(lv_display_t *disp)
{
	(void)disp;
	return last;
}

void lv_display_flush_ready(lv_display_t *disp)
{
	(void)disp;
	ready++;
}

lv_display_t *lv_display_get_default(void)
{
	return &display;
}

void lv_memset(void *dst, uint8_t value, size_t len)
{
	assert((uintptr_t)dst != front && value == 0 && len == DISPLAY_FB_BYTES);
}

void lv_ll_clear(lv_ll_t *list)
{
	assert(list == &display.sync_areas);
}

void lv_display_set_buffers(lv_display_t *disp, void *a, void *b, uint32_t size,
			    lv_display_render_mode_t mode)
{
	assert(disp == &display && (uintptr_t)a != front && (uintptr_t)b == front);
	assert(size == DISPLAY_FB_BYTES && mode == LV_DISPLAY_RENDER_MODE_DIRECT);
}

static void map_buffers(uint8_t *a, uint8_t *b)
{
	static const struct display_rect rects[] = {
		{ .x = 3, .y = 8, .w = 1, .h = 1 },
		{ .x = 0, .y = 15, .w = DISPLAY_W, .h = 2 },
	};

	assert(display_fb_base() == a && maps == 1u);
	assert(display_write(0u, 0u, DISPLAY_W, DISPLAY_H) == (uint16_t *)b);
	assert(display_present_rects(b, rects, 2u) == ULMK_OK);
	assert(swaps == 1u && front == (uintptr_t)b && cleaned_at_swap == 2u);
	assert(start[0] == front + 8u * STRIDE && bytes[0] == 32u);
	assert(start[1] == front + 15u * STRIDE && bytes[1] == 2u * STRIDE);
	swaps = 0u;
	cleaned = 0u;

	call_error = ULMK_ESRCH;
	assert(port_disp_map() == ULMK_ESRCH && maps == 1u);
	call_error = ULMK_OK;
	assert(port_disp_map() == ULMK_OK && maps == 2u);
	assert(buffers.info.width == DISPLAY_W && buffers.info.height == DISPLAY_H);
	assert(buffers.info.format == ULMK_SCREEN_RGB565);
	assert(buffers.info.caps & ULMK_SCREEN_CAP_VSYNC);
	assert(buffers.frame_bytes == DISPLAY_FB_BYTES);
	assert((uint8_t *)buffers.fb[0] == a && (uint8_t *)buffers.fb[1] == b);
}

static void frames(uint8_t *a, uint8_t *b)
{
	lv_area_t area = { .x1 = 3, .y1 = 8, .x2 = 3, .y2 = 10 };
	lv_area_t strip = { .x1 = 0, .y1 = 15, .x2 = DISPLAY_W - 1, .y2 = 16 };
	unsigned i;

	last = true;
	flush_cb(NULL, &area, a);
	assert(swaps == 1u && ready == 1u && front == (uintptr_t)a);
	assert(cleaned == 3u && cleaned_at_swap == 3u);
	for (i = 0u; i < 3u; i++) {
		assert(start[i] == front + (8u + i) * STRIDE && bytes[i] == 32u);
	}

	cleaned = 0u;
	last = false;
	flush_cb(NULL, &strip, b);
	assert(swaps == 1u && ready == 2u && !cleaned);
	area = (lv_area_t){ .x1 = 31, .y1 = 2, .x2 = 32, .y2 = 2 };
	last = true;
	flush_cb(NULL, &area, b);
	assert(swaps == 2u && ready == 3u && front == (uintptr_t)b);
	assert(cleaned == 5u && cleaned_at_swap == 5u);
	assert(start[0] == front + 15u * STRIDE && bytes[0] == 2u * STRIDE);
	assert(start[1] == front + 2u * STRIDE + 32u && bytes[1] == 64u);
	for (i = 0u; i < 3u; i++) {
		assert(start[i + 2u] == front + (8u + i) * STRIDE);
	}

	/* Overflow also forces a full clean on the other buffer's sync. */
	cleaned = 0u;
	last = false;
	for (i = 0u; i < MAX_DIRTY; i++) {
		flush_cb(NULL, &area, a);
	}
	last = true;
	flush_cb(NULL, &area, a);
	flush_cb(NULL, &strip, b);
	assert(swaps == 4u && cleaned == 2u);
	assert(start[0] == (uintptr_t)a && bytes[0] == DISPLAY_FB_BYTES);
	assert(start[1] == (uintptr_t)b && bytes[1] == DISPLAY_FB_BYTES);
	flush_cb(NULL, &area, a);
	assert(swaps == 5u && cleaned == 4u && bytes[2] == 64u);
	assert(bytes[3] == 2u * STRIDE);

	last = false;
	flush_cb(NULL, &area, b);
	assert(port_disp_blank() == ULMK_OK);
	last = true;
	flush_cb(NULL, &strip, a);
	assert(swaps == 7u && cleaned == 6u);
	assert(bytes[4] == DISPLAY_FB_BYTES && bytes[5] == DISPLAY_FB_BYTES);
	assert(!g_current_count && g_previous_count == 1u);
}

static void failures(uint8_t *fb)
{
	struct display_rect bad = { .x = DISPLAY_W - 1, .w = 2, .h = 1 };
	ulmk_screen_rect_t outside = { .x = DISPLAY_W - 1, .w = 2, .h = 1 };
	ulmk_msg_t msg = { .label = DISPLAY_MSG_RECT };
	unsigned before = swaps;

	cleaned = 0u;
	assert(display_present(fb + 2) == ULMK_EINVAL);
	assert(display_present_rects(fb, NULL, 1u) == ULMK_EINVAL);
	assert(display_present_rects(fb, &bad, 1u) == ULMK_EINVAL);
	assert(ulmk_screen_present_rects(&screen, fb, &outside, 1u) == ULMK_EINVAL);
	assert(ulmk_screen_present_rects(&screen, fb + 2, NULL, 0u) == ULMK_EINVAL);
	assert(dispatch(&msg) == ULMK_EINVAL);
	msg.words[1] = (uintptr_t)fb;
	msg.words[4] = UINT32_MAX;
	msg.words[5] = 1u;
	assert(dispatch(&msg) == ULMK_EINVAL);
	call_error = ULMK_ESRCH;
	assert(display_present(fb) == ULMK_ESRCH);
	assert(port_disp_blank() == ULMK_ESRCH);
	assert(!cleaned && swaps == before);
	call_error = ULMK_OK;
	cache_error = ULMK_EPERM;
	assert(present_frame(fb) == ULMK_EPERM && swaps == before);
	assert(port_disp_blank() == ULMK_EPERM && swaps == before);
	cache_error = ULMK_OK;
	swap_error = ULMK_ETIMEOUT;
	assert(present_frame(fb) == ULMK_ETIMEOUT && swaps == before + 1u);
	assert(port_disp_blank() == ULMK_ECANCELED && swaps == before + 1u);
	assert(display_flip() == ULMK_ECANCELED && swaps == before + 1u);
	assert(!display_write(0u, 0u, DISPLAY_W, DISPLAY_H));
	assert(g_previous_count == 1u);
}

int main(void)
{
	uint8_t *a = (uint8_t *)display_fb(0u);
	uint8_t *b = (uint8_t *)display_fb(1u);

	g_display_ep = 1u;
	back = (uintptr_t)b;
	front = (uintptr_t)a;
	assert(display_on(1) == ULMK_OK);
	assert((uintptr_t)a == ULMK_BOARD_SDRAM_BASE);
	assert((uintptr_t)b == (uintptr_t)a + DISPLAY_FB_BYTES && !display_fb(2u));
	map_buffers(a, b);
	frames(a, b);
	failures(b);
	assert(maps == 2u);
	return 0;
}
