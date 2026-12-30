# SPDX-License-Identifier: MIT
# Container invocation: docs/en/reference/index.md
ULMK ?= ../../ulmk
LINUM ?= ../../ulmk_boards/witte_linum
BUILD ?= /tmp/ulmk_apps_tests
FR := ../freertos
DISPLAY := $(LINUM)/drivers/display
TOUCH := $(LINUM)/drivers/touch
LV := ../lvgl_benchmark/src
CPPFLAGS := -I. -I$(ULMK)/include
PANEL_FLAGS := -I$(BUILD) -I$(LINUM) -I../deps/lvgl -DLV_CONF_SKIP \
	$(addprefix -I,$(wildcard $(LINUM)/drivers/*/include))
CFLAGS := -std=c11 -O2 -Wall -Wextra -Werror -ffunction-sections
LDFLAGS := -Wl,--gc-sections

.PHONY: all run clean gen_config
all: $(BUILD)/queue $(BUILD)/dirty $(BUILD)/panel

# The syscall mock needs no generated kernel configuration.
gen_config:
	mkdir -p $(BUILD)

$(BUILD)/queue: queue.c $(FR)/src/freertos_queue.c $(FR)/src/freertos_semphr.c \
		$(FR)/src/freertos_init.c $(FR)/src/freertos_task.c \
		$(FR)/src/freertos_timers.c $(FR)/src/freertos_priv.h ulmk_syscall_abi.h | gen_config
	$(CC) $(CFLAGS) $(CPPFLAGS) -I$(FR)/src -I$(FR)/include -DconfigTICK_RATE_HZ=100 \
		$(filter %.c,$^) $(LDFLAGS) -o $@

$(BUILD)/ulmk/resources.h: $(LINUM)/dts/board.dts $(LINUM)/dts/zephyr.dts \
		$(ULMK)/tools/gen_resources.py | gen_config
	python3 -B $(ULMK)/tools/gen_resources.py $< $(BUILD)

$(BUILD)/dirty: dirty.c $(LV)/port_disp.c $(LV)/port_disp.h ulmk_syscall_abi.h \
		$(DISPLAY)/include/display.h $(DISPLAY)/src/client.c $(DISPLAY)/src/server.c \
		$(DISPLAY)/src/_hardware.h \
		$(DISPLAY)/src/display_internal.h $(LINUM)/board_cache.c $(LINUM)/board_cache.h \
		$(BUILD)/ulmk/resources.h
	$(CC) $(CFLAGS) $(CPPFLAGS) $(PANEL_FLAGS) -I$(DISPLAY)/src \
		dirty.c $(DISPLAY)/src/client.c $(LINUM)/board_cache.c $(LDFLAGS) -o $@

$(BUILD)/panel: panel.c $(LINUM)/board_services.c $(LINUM)/board_services.h \
		$(TOUCH)/src/client.c $(TOUCH)/src/touch_internal.h $(LV)/port_indev.c \
		$(LV)/root_thread.c $(LV)/port_tick.c ulmk_syscall_abi.h $(BUILD)/ulmk/resources.h
	$(CC) $(CFLAGS) $(CPPFLAGS) $(PANEL_FLAGS) -I$(TOUCH)/src \
		$(filter-out $(LV)/port_indev.c,$(filter %.c,$^)) $(LDFLAGS) -o $@

run: all
	$(BUILD)/queue
	$(BUILD)/dirty
	$(BUILD)/panel

clean:
	$(RM) $(BUILD)/queue $(BUILD)/dirty $(BUILD)/panel $(BUILD)/ulmk/resources.h \
		$(BUILD)/board.dtb $(BUILD)/resources.ld $(BUILD)/resources.c
