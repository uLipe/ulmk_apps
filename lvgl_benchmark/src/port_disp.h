/* SPDX-License-Identifier: MIT */
#ifndef PORT_DISP_H
#define PORT_DISP_H

#include <lvgl.h>

lv_display_t *port_disp_init(void);
int port_disp_blank(void);

#endif /* PORT_DISP_H */
