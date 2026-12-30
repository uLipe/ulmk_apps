/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include "server.c"
#include "../lvgl_benchmark/src/port_disp.c"

#define STRIDE	(DISPLAY_W * DISPLAY_BPP)

static lv_display_t screen;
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

/* Real LVGL callback, client, server geometry checks and cache operations.
 * Only the transport, cache syscalls and LTDC swap are simulated.
 */
uint32_t mock_syscall(uint32_t nr, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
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
		display_pack_reply(msg, rc, msg->label == DISPLAY_MSG_WRITE ? back : 0u);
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
	return &screen;
}

void lv_memset(void *dst, uint8_t value, size_t len)
{
	assert((uintptr_t)dst != front && value == 0 && len == DISPLAY_FB_BYTES);
}

void lv_ll_clear(lv_ll_t *list)
{
	assert(list == &screen.sync_areas);
}

void lv_display_set_buffers(lv_display_t *disp, void *a, void *b, uint32_t size,
			    lv_display_render_mode_t mode)
{
	assert(disp == &screen && (uintptr_t)a != front && (uintptr_t)b == front);
	assert(size == DISPLAY_FB_BYTES && mode == LV_DISPLAY_RENDER_MODE_DIRECT);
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
	ulmk_msg_t msg = { .label = DISPLAY_MSG_RECT };
	unsigned before = swaps;

	cleaned = 0u;
	assert(display_present(fb + 2) == ULMK_EINVAL);
	assert(display_present_rects(fb, NULL, 1u) == ULMK_EINVAL);
	assert(display_present_rects(fb, &bad, 1u) == ULMK_EINVAL);
	assert(dispatch(&msg) == ULMK_EINVAL);
	msg.words[1] = (uintptr_t)fb;
	msg.words[4] = UINT32_MAX;
	msg.words[5] = 1u;
	assert(dispatch(&msg) == ULMK_EINVAL);
	call_error = ULMK_ESRCH;
	assert(display_present(fb) == ULMK_ESRCH);
	assert(!cleaned && swaps == before);
	call_error = ULMK_OK;
	cache_error = ULMK_EPERM;
	assert(present_frame(fb) == ULMK_EPERM && swaps == before);
	assert(port_disp_blank() == ULMK_EPERM && swaps == before);
	cache_error = ULMK_OK;
	swap_error = ULMK_ETIMEOUT;
	assert(present_frame(fb) == ULMK_ETIMEOUT && swaps == before + 1u);
	assert(display_flip() == ULMK_ECANCELED && swaps == before + 1u);
	assert(!display_write(0u, 0u, DISPLAY_W, DISPLAY_H));
	assert(g_previous_count == 1u);
}

int main(void)
{
	uint8_t *a = display_fb_base();
	uint8_t *b = (uint8_t *)display_fb(1u);

	g_display_ep = 1u;
	back = (uintptr_t)a;
	assert(display_on(1) == ULMK_OK);
	assert(a && a == (uint8_t *)display_fb(0u));
	assert((uintptr_t)b == (uintptr_t)a + DISPLAY_FB_BYTES && !display_fb(2u));
	frames(a, b);
	failures(b);
	assert(maps == 1u);
	return 0;
}
