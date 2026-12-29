# SPDX-License-Identifier: MIT
# Container invocation: docs/en/reference/index.md
ULMK ?= ../../ulmk
BUILD ?= /tmp/ulmk_apps_tests
FR := ../freertos
CPPFLAGS := -I. -I$(ULMK)/include
CFLAGS := -std=c11 -O2 -Wall -Wextra -Werror -ffunction-sections
LDFLAGS := -Wl,--gc-sections

.PHONY: all run clean gen_config
all: $(BUILD)/queue $(BUILD)/dirty

# The syscall mock needs no generated kernel configuration.
gen_config:
	mkdir -p $(BUILD)

$(BUILD)/queue: queue.c $(FR)/src/freertos_queue.c $(FR)/src/freertos_semphr.c \
		$(FR)/src/freertos_init.c $(FR)/src/freertos_task.c \
		$(FR)/src/freertos_timers.c $(FR)/src/freertos_priv.h ulmk_syscall_abi.h | gen_config
	$(CC) $(CFLAGS) $(CPPFLAGS) -I$(FR)/src -I$(FR)/include -DconfigTICK_RATE_HZ=100 \
		$(filter %.c,$^) $(LDFLAGS) -o $@

$(BUILD)/dirty: dirty.c ../lvgl_benchmark/src/port_disp.c ulmk_syscall_abi.h \
		../ulmk_device_classes/include/ulmk_device_display.h | gen_config
	$(CC) $(CFLAGS) $(CPPFLAGS) -I../deps/lvgl -DLV_CONF_SKIP \
		-I$(ULMK)/boards/qemu_mps2_an500 -DULMK_BOARD_CONFIG_H \
		-I$(ULMK)/components/ulmk_device_manager/include \
		-I../ulmk_device_classes/include dirty.c $(LDFLAGS) -o $@

run: all
	$(BUILD)/queue
	$(BUILD)/dirty

clean:
	$(RM) $(BUILD)/queue $(BUILD)/dirty
