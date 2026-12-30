# 5. Bring an application to a new target

[![Leia esta documentação em Português (Brasil)](../../assets/icons/pt-BR.svg)](../../pt-BR/porting/index.md)

If the same source prints rounds on one system and stays silent on another,
start with the smallest question: can a user thread print anything at all?
Add one service at a time. The point of the board contract is to let the
application ask for a result without learning a peripheral's registers.
It is a source-level agreement; rebuild for each target.

## Establish output and time

Start with [silicon_baseline](../../../silicon/silicon_baseline/src/root_thread.c).
It calls `board_console_start(info)` directly, creates a user thread and
prints a greeting followed by `SILICON_BASELINE: PASS`. It does not need
the board timer. Once this works, use [the ping_pong root](../../../ping_pong/src/root_thread.c)
to exercise the combined startup path.

| Application need | What the BSP must supply |
| --- | --- |
| Start services from the root | `board_services_init(info)` prepares console and time before clients run. |
| Print | `board_console_puts` and `board_console_putc` send output to the console server. LVGL and the IPC mesh also use `board_console_printf`. |
| Wait | `board_timer_start(info)` prepares timekeeping; `board_timer_sleep_us(us)` blocks the caller. The unit of the argument does not guarantee microsecond resolution. |
| Measure an interval | `board_timer_now_ticks()` reads a running counter; `board_timer_ticks_to_ns(delta)` converts a difference using its frequency. |
| Advance the UI | On Linum the [LVGL clock](../../../lvgl_benchmark/src/port_tick.c) asks the root for milliseconds over IPC. Only the root reads TIM2. |

Console output and sleep alone do not qualify a clock for measurement.
For instance, the tutorial's `qemu_tc3xx` sleep works but its tick reader
returns zero. RISC-V virt reads CLINT `mtime`. The
[stress program](../../../silicon/silicon_stress/src/root_thread.c) also
needs clock definitions, linker symbols and `ulmk_board_hil_mark`. Check the
selected case for extra hooks, interrupt sources or memory resources.

For a timer based on a hardware compare, start its server from the root.
The client sends the duration and blocks. The server arms the compare,
waits for an interrupt notification, clears the device condition,
acknowledges the interrupt and replies. A notification carries event bits,
not an entire request. If kernel sleep already provides the required
resolution, use it directly. Neither design needs a spin delay.

## Migrate from device paths to native IPC

TC275 Lite and Witte Linum no longer register physical drivers with the
Device Manager (DM). There is no compatibility switch. The ESP32-P4 BSP
has been removed; the graphics examples now target Linum with SDRAM.

1. Remove `ulmk_device_manager` and `ulmk_device_classes` from the native
   component's `REQUIRES`, as in [display_hello](../../../display_hello/CMakeLists.txt).
   Remove `board_devices` registration, `ulmk_open()` and `ulmk_dev_t`
   handles. Include only public service and driver headers. Rebuild cleanly
   with a matching BSP. Do not import a private codec or vendor HAL.
2. On TC275, remove the `_dm` suffix from the ADC, CAN, PWM and GPIO demos.
   Call `board_services_start(info)` once in the root. It already starts GPIO.
   Start optional controllers with `adc_init`, `can_init` or `pwm_init` and
   check for `ULMK_TID_INVALID` before starting clients. Check operation
   results separately, for example `adc_read(0u, &raw)` before using `raw`.
3. On Linum use `board_panel_init(info, flags)` **instead of** the general
   service initializer. Select only the required chain below. Check `ULMK_OK`
   before starting workers. Do not repeat a partial startup. Driver clients
   still use IPC; MMIO stays in the controller's server.

| Application | Flags and native operations |
|---|---|
| [display_hello](../../../display_hello/src/root_thread.c) | `BOARD_PANEL_DISPLAY` checks SDRAM, starts display and PWM backlight. Use `display_fb_base()`, `display_fb(1u)` and `display_present()`. |
| [display_touch](../../../display_touch/src/root_thread.c) | `BOARD_PANEL_TOUCH` starts the DMA, I2C and touch chain. `touch_poll()` returns `1` with coordinates, `0` for release or a negative error. Use `touch_wait` for an edge and `touch_read_xy` for a checked coordinate read. |
| [lvgl_benchmark](../../../lvgl_benchmark/src/root_thread.c) | Combine both flags in one call. Give the rendering thread `ULMK_CAP_MAP_SHARED` and the SDRAM resource at creation. No register access is needed. |

## Check the picture in memory

Map SDRAM once with `display_fb_base()` **in the drawing thread**. Check
for `NULL` before using either framebuffer. The mapping also covers the
[LVGL heap](../../../lvgl_benchmark/lv_conf.h). Getting an address with
`display_fb()` is not a grant. Keep the two RGB565 buffers disjoint from
the heap. Only draw into the back buffer.

In [DIRECT mode](../../../lvgl_benchmark/src/port_disp.c), only the last
flush presents the frame. Pass the current and previous dirty areas to
`display_present_rects()` because LVGL copies the previous changes into the
other buffer. Convert inclusive bounds to extents: `x2 - x1 + 1` and
`y2 - y1 + 1`. An invalid area or more than 32 areas in a frame forces a
full `display_present()` for that frame and the next. The server handles
cache maintenance and the synchronized switch. On failure stop drawing:
which buffer the panel is reading may be unknown.

## Test the generic DM independently

`ulmk/components/ulmk_device_manager` still provides a registry for independent
users. The [class contracts](../../../ulmk_device_classes/CMakeLists.txt) for
[display](../../../ulmk_device_classes/include/ulmk_device_display.h),
[input](../../../ulmk_device_classes/include/ulmk_device_input.h),
[CAN](../../../ulmk_device_classes/include/ulmk_device_can.h),
[PWM](../../../ulmk_device_classes/include/ulmk_device_pwm.h),
[ADC](../../../ulmk_device_classes/include/ulmk_device_adc.h) and
[GPIO](../../../ulmk_device_classes/include/ulmk_device_gpio.h) do not create
or publish BSP devices.

Build [silicon_device_manager](../../../silicon/silicon_device_manager/CMakeLists.txt)
as its own root. It explicitly requests both components. Its [simulated
servers](../../../silicon/silicon_device_manager/src/root_thread.c) implement
echo, display and input. The 8-byte echo fits inline; the 48-byte transfer
exercises a memory grant. A pass does not validate physical hardware.

Next: [Choose the checks for this port](../reference/index.md).
