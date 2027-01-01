/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <lvgl.h>
#include <ulmk/input.h>
#include "board_console.h"
#include "port_indev.h"

/* doc:start pointer */
static ulmk_input_t input;

static void indev_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
	static lv_point_t point;
	static lv_indev_state_t state = LV_INDEV_STATE_RELEASED;
	ulmk_input_event_t event;
	lv_point_t next = point;
	lv_indev_state_t next_state = state;
	int rc;

	(void)indev;
	while ((rc = ulmk_input_read(&input, &event)) == 1) {
		if (event.type == ULMK_INPUT_SYNC) {
			point = next;
			state = next_state;
			break;
		}
		if (event.type == ULMK_INPUT_ABS && event.code == ULMK_INPUT_ABS_X) {
			next.x = event.value;
		} else if (event.type == ULMK_INPUT_ABS && event.code == ULMK_INPUT_ABS_Y) {
			next.y = event.value;
		} else if (event.type == ULMK_INPUT_KEY && event.code == ULMK_INPUT_KEY_TOUCH) {
			next_state = event.value ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
		}
	}
	if (rc < 0) {
		board_console_printf("lvgl: touch err=%d\r\n", rc);
	}
	data->point = point;
	data->state = state;
}
/* doc:end pointer */

lv_indev_t *port_indev_init(lv_display_t *disp)
{
	ulmk_input_info_t info;
	lv_indev_t *indev;

	if (ulmk_device_open("/dev/input0", &input.dev) != ULMK_OK ||
	    ulmk_input_info(&input, &info) != ULMK_OK ||
	    !(info.caps & ULMK_INPUT_CAP_POINTER)) {
		return NULL;
	}
	indev = lv_indev_create();
	if (!indev) {
		return NULL;
	}
	lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
	lv_indev_set_read_cb(indev, indev_read_cb);
	lv_indev_set_display(indev, disp);
	return indev;
}
