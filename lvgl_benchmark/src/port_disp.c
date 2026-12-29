/* SPDX-License-Identifier: MIT */
/*
 * LVGL display port — DIRECT dual-buffer via ulmk_device_manager display class.
 *
 * Paint into buffers from ulmk_disp_get_fb(); on last flush, pass dirty
 * rects via ulmk_disp_write_present() (ulmk_write) so the board adapter
 * owns cache maintenance + present.
 */
#include <stdint.h>
#include <lvgl.h>
#include <ulmk_device.h>
#include <ulmk_device_display.h>
#include "board_config.h"
#include "board_console.h"
#include "board_timer.h"
#include "port_disp.h"

#include "src/display/lv_display_private.h"

#define MAX_DIRTY	32u

static ulmk_dev_t *g_disp_dev;
static uint16_t *g_fb0;
static uint16_t *g_fb1;
static uint32_t g_fb_bytes;
static uint32_t g_fps_frames;
static uint32_t g_fps_t0_ms;

static struct ulmk_disp_rect g_previous[MAX_DIRTY];
static struct ulmk_disp_rect g_present_rects[MAX_DIRTY * 2u];
static uint16_t g_previous_count;
static uint16_t g_current_count;

static void report_fps(void)
{
	uint32_t now;

	g_fps_frames++;
	now = board_timer_now_ms();
	if (g_fps_t0_ms == 0u) {
		g_fps_t0_ms = now;
		return;
	}
	if ((now - g_fps_t0_ms) >= 5000u) {
		board_console_printf("lvgl fps=%u/5s (~%u)\r\n", g_fps_frames,
				     g_fps_frames / 5u);
		g_fps_frames = 0u;
		g_fps_t0_ms = now;
	}
}

static void reset_dirty(void)
{
	g_previous_count = 0u;
	g_current_count = 0u;
}

static void record_dirty(const lv_area_t *area)
{
	if (g_current_count == MAX_DIRTY) {
		return;
	}

	/* LVGL includes both endpoints; the device expects extents. */
	g_present_rects[g_current_count++] = (struct ulmk_disp_rect){
		.x = (int16_t)area->x1,
		.y = (int16_t)area->y1,
		.w = (int16_t)(area->x2 - area->x1 + 1),
		.h = (int16_t)(area->y2 - area->y1 + 1),
	};
}

static void present_frame(uint8_t *px_map)
{
	uint16_t i;

	/* DIRECT also syncs the previous frame's changes into this buffer. */
	for (i = 0u; i < g_previous_count; i++) {
		g_present_rects[g_current_count + i] = g_previous[i];
	}
	(void)ulmk_disp_write_present(g_disp_dev, px_map,
				      g_present_rects,
				      g_current_count + g_previous_count);
	report_fps();

	g_previous_count = g_current_count;
	for (i = 0u; i < g_current_count; i++) {
		g_previous[i] = g_present_rects[i];
	}
	g_current_count = 0u;
}

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
	record_dirty(area);
	if (lv_display_flush_is_last(disp)) {
		present_frame(px_map);
	}
	lv_display_flush_ready(disp);
}

lv_display_t *port_disp_init(ulmk_dev_t *disp_dev)
{
	lv_display_t *disp;
	void *fb0;
	void *fb1;
	uint32_t w;
	uint32_t h;
	uint32_t stride;
	uint32_t n_fb;
	int rc;

	if (!disp_dev) {
		return NULL;
	}
	g_disp_dev = disp_dev;

	rc = ulmk_disp_info(disp_dev, &w, &h, NULL, &stride, &n_fb);
	if (rc != ULMK_OK || w == 0u || h == 0u || n_fb < 2u) {
		return NULL;
	}

	g_fb_bytes = stride * h;
	rc = ulmk_disp_get_fb(disp_dev, 0u, &fb0);
	if (rc != ULMK_OK || !fb0) {
		return NULL;
	}
	rc = ulmk_disp_get_fb(disp_dev, 1u, &fb1);
	if (rc != ULMK_OK || !fb1) {
		return NULL;
	}

	g_fb0 = (uint16_t *)fb0;
	g_fb1 = (uint16_t *)fb1;
	lv_memzero(g_fb0, g_fb_bytes);
	lv_memzero(g_fb1, g_fb_bytes);
	(void)ulmk_disp_write_present(disp_dev, g_fb1, NULL, 0u);

	reset_dirty();

	disp = lv_display_create((int32_t)w, (int32_t)h);
	if (!disp) {
		return NULL;
	}

	lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
	lv_display_set_flush_cb(disp, flush_cb);
	lv_display_set_buffers(disp, g_fb0, g_fb1, g_fb_bytes,
			       LV_DISPLAY_RENDER_MODE_DIRECT);
	board_console_printf("lvgl DIRECT %ux%u via /dev/disp0\r\n",
			     (unsigned)w, (unsigned)h);
	return disp;
}

void port_disp_blank(void)
{
	lv_display_t *disp = lv_display_get_default();

	if (g_fb0) {
		lv_memzero(g_fb0, g_fb_bytes);
	}
	if (g_fb1) {
		lv_memzero(g_fb1, g_fb_bytes);
	}

	if (disp) {
		lv_ll_clear(&disp->sync_areas);
		disp->inv_p = 0;
		if (g_fb0 && g_fb1) {
			lv_display_set_buffers(disp, g_fb0, g_fb1, g_fb_bytes,
					       LV_DISPLAY_RENDER_MODE_DIRECT);
		}
	}

	reset_dirty();
	if (g_disp_dev && g_fb1) {
		(void)ulmk_disp_write_present(g_disp_dev, g_fb1, NULL, 0u);
	}
}
