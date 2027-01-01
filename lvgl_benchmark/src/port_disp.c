/* SPDX-License-Identifier: MIT */
#include <stdbool.h>
#include <stdint.h>
#include <lvgl.h>
#include <ulmk/screen.h>
#include "board_console.h"
#include "port_disp.h"

#include "src/display/lv_display_private.h"

#define MAX_DIRTY	32u

static uint32_t g_fps_frames;
static uint32_t g_fps_t0_ms;

static ulmk_dev_t screen;
static ulmk_screen_buffers_t buffers;
static ulmk_screen_rect_t g_previous[MAX_DIRTY];
static ulmk_screen_rect_t g_present_rects[MAX_DIRTY * 2u];
static uint16_t g_previous_count;
static uint16_t g_current_count;
static bool g_previous_full;
static bool g_current_full;

static void report_fps(void)
{
	uint32_t now;

	g_fps_frames++;
	now = lv_tick_get();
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

static void record_dirty(const lv_area_t *area)
{
	if (g_current_full || g_current_count == MAX_DIRTY ||
	    area->x1 < 0 || area->y1 < 0 || area->x2 < area->x1 ||
	    area->y2 < area->y1 || area->x2 >= buffers.info.width ||
	    area->y2 >= buffers.info.height) {
		g_current_full = true;
		return;
	}

	/* LVGL includes both endpoints; the driver expects extents. */
	g_present_rects[g_current_count++] = (ulmk_screen_rect_t){
		.x = (uint16_t)area->x1,
		.y = (uint16_t)area->y1,
		.w = (uint16_t)(area->x2 - area->x1 + 1),
		.h = (uint16_t)(area->y2 - area->y1 + 1),
	};
}

static int present_frame(uint8_t *px_map)
{
	uint16_t i;
	int rc;

	/* DIRECT also syncs the previous frame's changes into this buffer. */
	if (g_current_full || g_previous_full) {
		rc = ulmk_screen_present_rects(&screen, px_map, NULL, 0u);
	} else {
		for (i = 0u; i < g_previous_count; i++) {
			g_present_rects[g_current_count + i] = g_previous[i];
		}
		rc = ulmk_screen_present_rects(&screen, px_map, g_present_rects,
					       g_current_count + g_previous_count);
	}
	if (rc != ULMK_OK) {
		return rc;
	}
	report_fps();

	g_previous_full = g_current_full;
	g_previous_count = g_current_full ? 0u : g_current_count;
	for (i = 0u; i < g_previous_count; i++) {
		g_previous[i] = g_present_rects[i];
	}
	g_current_count = 0u;
	g_current_full = false;
	return ULMK_OK;
}

/* doc:start flush */
static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
	record_dirty(area);
	if (lv_display_flush_is_last(disp) && present_frame(px_map) != ULMK_OK) {
		/* Ownership after a failed vsync is unknown. Do not reuse either FB. */
		board_console_puts("lvgl: present failed\r\n");
		ulmk_thread_exit();
	}
	lv_display_flush_ready(disp);
}
/* doc:end flush */

/* doc:start map */
int port_disp_map(void)
{
	int rc = ulmk_device_open("/dev/screen0", &screen);

	return rc == ULMK_OK ? ulmk_screen_map(&screen, &buffers) : rc;
}
/* doc:end map */

lv_display_t *port_disp_init(void)
{
	lv_display_t *disp;

	disp = lv_display_create(buffers.info.width, buffers.info.height);
	if (!disp) {
		return NULL;
	}

	lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
	lv_display_set_flush_cb(disp, flush_cb);
	if (port_disp_blank() != ULMK_OK) {
		return NULL;
	}
	board_console_printf("lvgl DIRECT %ux%u\r\n", buffers.info.width, buffers.info.height);
	return disp;
}

int port_disp_blank(void)
{
	lv_display_t *disp = lv_display_get_default();
	uint16_t *back;
	uint16_t *next;
	int rc;

	if (!disp) {
		return ULMK_EINVAL;
	}
	rc = ulmk_screen_back(&screen, &buffers, &back);
	if (rc != ULMK_OK) {
		return rc;
	}
	next = buffers.fb[back == buffers.fb[0] ? 1u : 0u];
	lv_memzero(back, buffers.frame_bytes);
	rc = ulmk_screen_present_rects(&screen, back, NULL, 0u);
	if (rc != ULMK_OK) {
		return rc;
	}
	lv_memzero(next, buffers.frame_bytes);
	lv_ll_clear(&disp->sync_areas);
	disp->inv_p = 0;
	lv_display_set_buffers(disp, next, back, buffers.frame_bytes,
			       LV_DISPLAY_RENDER_MODE_DIRECT);

	/* The first draw target was cleared in full after the swap. */
	g_previous_full = true;
	g_current_full = false;
	g_previous_count = 0u;
	g_current_count = 0u;
	return ULMK_OK;
}
