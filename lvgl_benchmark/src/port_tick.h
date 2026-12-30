/* SPDX-License-Identifier: MIT */
#ifndef PORT_TICK_H
#define PORT_TICK_H

#include <stdint.h>

int port_tick_create(void);
void port_tick_serve(void);
void port_tick_init(void);
uint32_t ulmk_lvgl_idle_percent(void);

#endif /* PORT_TICK_H */
