# SPDX-License-Identifier: MIT
# Container invocation: docs/en/reference/index.md
ULMK ?= ../../ulmk
LINUM ?= ../../ulmk_boards/witte_linum
DRIVERS ?= ../../ulmk_userspace_drivers
BUILD ?= /tmp/ulmk_apps_tests
FR := ../freertos
DISPLAY := $(LINUM)/drivers/display
TOUCH := $(LINUM)/drivers/touch
LV := ../lvgl_benchmark/src
SCREEN := $(DRIVERS)/classes/screen/client.c $(DRIVERS)/classes/screen/_protocol.h
SCREEN_SERVER := $(DRIVERS)/classes/screen/server.c $(DRIVERS)/classes/screen/_hardware.h
DEVICE_HEADERS := $(DRIVERS)/include/ulmk_device.h $(DRIVERS)/include/ulmk/screen.h
CPPFLAGS := -I. -I$(ULMK)/include
PANEL_FLAGS := -I$(BUILD) -I$(LINUM) -I../deps/lvgl -DLV_CONF_SKIP \
	-I$(DRIVERS)/include -I$(DRIVERS)/classes -DULMK_USERSPACE_DRIVERS \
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

$(BUILD)/ulmk/resources.h $(BUILD)/resources.c $(BUILD)/board.dtb &: \
		$(LINUM)/dts/board.dts $(LINUM)/dts/zephyr.dts \
		$(ULMK)/tools/gen_resources.py | gen_config
	python3 -B $(ULMK)/tools/gen_resources.py $< $(BUILD)

$(BUILD)/devices.inc: $(BUILD)/board.dtb $(DRIVERS)/tools/gen_devices.py
	python3 -B $(DRIVERS)/tools/gen_devices.py $< $@ screen0 input0

$(BUILD)/dirty: dirty.c $(LV)/port_disp.c $(LV)/port_disp.h ulmk_syscall_abi.h \
		$(DISPLAY)/include/display.h $(DISPLAY)/src/client.c $(DISPLAY)/src/server.c \
		$(DISPLAY)/src/_hardware.h $(LINUM)/drivers/common/_startup.h \
		$(LINUM)/board_cache.c $(LINUM)/board_cache.h \
		$(DRIVERS)/tests/conformance/screen/_ipc.h $(SCREEN_SERVER) \
		$(SCREEN) $(DEVICE_HEADERS) $(BUILD)/ulmk/resources.h
	$(CC) $(CFLAGS) $(CPPFLAGS) $(PANEL_FLAGS) -I$(DISPLAY)/src \
		-I$(DRIVERS)/tests/conformance -pthread \
		$(filter-out $(LV)/port_disp.c,$(filter %.c,$^)) $(LDFLAGS) -o $@

$(BUILD)/panel: panel.c $(LINUM)/board_services.c $(LINUM)/board_services.h \
		$(DISPLAY)/include/display.h $(TOUCH)/include/touch.h \
		$(TOUCH)/src/client.c $(DRIVERS)/classes/input/_protocol.h \
		$(LV)/port_indev.c $(LV)/port_indev.h $(LV)/port_disp.c $(LV)/port_disp.h \
		$(LV)/root_thread.c $(LV)/port_tick.c ulmk_syscall_abi.h \
		$(SCREEN) $(DEVICE_HEADERS) $(DRIVERS)/include/ulmk/input.h \
		$(DRIVERS)/classes/pwm/_protocol.h $(DRIVERS)/classes/i2c/_protocol.h \
		$(DRIVERS)/classes/pwm/start.c $(DRIVERS)/classes/i2c/start.c \
		$(DRIVERS)/classes/input/client.c $(DRIVERS)/manager/bootstrap.c \
		$(DRIVERS)/manager/registry.c $(DRIVERS)/manager/device_internal.h \
		$(DRIVERS)/include/ulmk/driver.h $(BUILD)/devices.inc \
		$(BUILD)/ulmk/resources.h $(BUILD)/resources.c
	$(CC) $(CFLAGS) $(CPPFLAGS) $(PANEL_FLAGS) \
		$(filter %.c,$^) $(LDFLAGS) -o $@

run: all
	$(BUILD)/queue
	$(BUILD)/dirty
	$(BUILD)/panel

clean:
	$(RM) $(BUILD)/queue $(BUILD)/dirty $(BUILD)/panel $(BUILD)/ulmk/resources.h \
		$(BUILD)/board.dtb $(BUILD)/resources.ld $(BUILD)/resources.c $(BUILD)/devices.inc
