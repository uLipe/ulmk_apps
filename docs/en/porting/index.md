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
| Advance the UI | `board_timer_now_ms()` supplies the [LVGL clock](../../../lvgl_benchmark/src/port_tick.c). |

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

## Connect a name to a server

The **device manager** (DM) is the directory for named services. Its generic
operations live in `ulmk/components/ulmk_device_manager`. This repository's
[class component](../../../ulmk_device_classes/CMakeLists.txt) defines the
meaning of each operation. The BSP supplies the adapter between that
agreement and a driver. Portable code may include service and configuration
headers; keep register access and kit-specific demos in `ulmk_boards`.

1. Have the root call `board_devices_register()` for the graphics programs.
   Other BSPs may expose individual `board_devices_register_*` helpers.
   Initialize the registry with `ulmk_dev_manager_init()` once.
2. Start each driver instance and its `*_dm` adapter from the root. Give
   the adapter its own endpoint and real server thread ID. Register the
   path, endpoint, server ID, class and instance using `ulmk_dev_register`.
   `ulmk_dev_serve()` can dispatch the adapter's operations on that thread.
3. `ulmk_open()` looks up the path and sends an open request to the server.
   Later reads, writes and control requests use the returned handle. Check
   every result and call `ulmk_close()` when done. A client sends messages;
   it never runs the hardware driver on its own stack.

The [DM check](../../../silicon/silicon_device_manager/src/root_thread.c)
builds its own echo, display and input servers. Follow `test_echo` from
`start_server` through registration, open and close. The 8-byte echo fits
inside the message. The 48-byte case
exercises a larger transfer, where a **grant** lets a peer access memory.
Keep that memory valid while it is in use. A grant can be revoked. A copied
address by itself gives no permission. This check validates message formats,
not a physical panel.

## Pick the class by the data it exchanges

| Class and typical path | Contract |
| --- | --- |
| [Display](../../../ulmk_device_classes/include/ulmk_device_display.h) `1`, `/dev/dispN` | Query width, height, bits per pixel, stride in bytes and buffer count. Get buffers by index, turn output on and present a frame. |
| [Input](../../../ulmk_device_classes/include/ulmk_device_input.h) `2`, `/dev/inputN` | A nonblocking read returns an 8-byte event (`x`, `y`, state, padding), zero when idle or a negative error. Wait/submit are optional. |
| [CAN](../../../ulmk_device_classes/include/ulmk_device_can.h) `3`, `/dev/canN` | Send or receive an ID, length code and up to eight data bytes. |
| [PWM](../../../ulmk_device_classes/include/ulmk_device_pwm.h) `4`, `/dev/pwmN` | Set channel, frequency in Hz and duty in thousandths; enable separately. |
| [ADC](../../../ulmk_device_classes/include/ulmk_device_adc.h) `5`, `/dev/adcN` | Configure and select a channel. The read helper expects a full 16-bit sample and returns `ULMK_OK` on success. |
| [GPIO](../../../ulmk_device_classes/include/ulmk_device_gpio.h) `6`, `/dev/gpioN` | Configure pin direction and pull, write a pin/value pair or read a pin. |

## Check the picture in memory

The [LVGL display port](../../../lvgl_benchmark/src/port_disp.c) uses two
RGB565 buffers in DIRECT mode. Budget `2 × stride × height` bytes for the
images, plus a separate [LVGL heap](../../../lvgl_benchmark/lv_conf.h).
Expose both regions to the rendering thread. The port converts LVGL's
inclusive coordinates to widths and heights. Only the last flush presents
the frame. It includes the previous frame's changes because DIRECT copies
them into the other buffer. Blanking clears this history. The display helper sends
an 8-byte header containing a 32-bit buffer address and a rectangle count.
If the list will not fit inline, it sends a full-frame request with count
zero. The adapter handles cache maintenance and presentation.

**Exercise.** With a 20-byte inline limit and 8 bytes per rectangle, what
happens with two rectangles? The request would need 24 bytes, so expect
only the full-frame header. Check the implementation of `ulmk_disp_write_present`
before adding support for larger lists.

Next: [Choose the checks for this port](../reference/index.md).
