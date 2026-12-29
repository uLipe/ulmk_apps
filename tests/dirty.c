/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

uint32_t board_timer_now_ms(void)
{
	return 1u;
}

/* Exercise the private callback but inspect the real display-class payload. */
#include "../lvgl_benchmark/src/port_disp.c"

static ulmk_dev_t device;
static uint8_t frame[2];
static bool last;
static unsigned ready;
static unsigned writes;
static struct ulmk_disp_present_hdr header;
static struct ulmk_disp_rect rect;

int ulmk_write(ulmk_dev_t *dev, const void *buf, size_t len)
{
	assert(dev == &device && len >= sizeof(header));
	memcpy(&header, buf, sizeof(header));
	assert(header.n_rects <= 1u);
	assert(len == sizeof(header) + header.n_rects * sizeof(rect));
	if (header.n_rects) {
		memcpy(&rect, (const uint8_t *)buf + sizeof(header), sizeof(rect));
	}
	writes++;
	return ULMK_OK;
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
	return NULL;
}

void lv_memset(void *dst, uint8_t value, size_t len)
{
	memset(dst, value, len);
}

void lv_ll_clear(lv_ll_t *list)
{
	(void)list;
	assert(0);
}

void lv_display_set_buffers(lv_display_t *disp, void *a, void *b, uint32_t size,
			    lv_display_render_mode_t mode)
{
	(void)disp;
	(void)a;
	(void)b;
	(void)size;
	(void)mode;
	assert(0);
}

int main(void)
{
	lv_area_t area = { .x1 = 3, .y1 = 8, .x2 = 3, .y2 = 10 };
	unsigned i;

	g_disp_dev = &device;
	last = true;
	flush_cb(NULL, &area, &frame[0]);
	assert(writes == 1u && ready == 1u && header.n_rects == 1u);
	assert(header.fb_ptr == (uint32_t)(uintptr_t)&frame[0]);
	assert(rect.x == 3 && rect.y == 8 && rect.w == 1 && rect.h == 3);

	/* Previous + current exceeds the inline limit even on a single flush. */
	area.x2 = 6;
	flush_cb(NULL, &area, &frame[1]);
	assert(writes == 2u && ready == 2u && header.n_rects == 0u);
	assert(header.fb_ptr == (uint32_t)(uintptr_t)&frame[1]);

	last = false;
	for (i = 0u; i < 40u; i++) {
		flush_cb(NULL, &area, &frame[0]);
	}
	assert(writes == 2u && ready == 42u);
	last = true;
	flush_cb(NULL, &area, &frame[0]);
	assert(writes == 3u && ready == 43u && header.n_rects == 0u);

	/* Blanking also discards a partially recorded frame. */
	last = false;
	flush_cb(NULL, &area, &frame[1]);
	port_disp_blank();
	last = true;
	flush_cb(NULL, &area, &frame[0]);
	assert(writes == 4u && ready == 45u && header.n_rects == 1u);
	assert(rect.w == 4 && rect.h == 3);
	return 0;
}
