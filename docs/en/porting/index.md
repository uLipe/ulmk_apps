# 5. Bring an application to a new target

[![Leia esta documentação em Português (Brasil)](../../assets/icons/pt-BR.svg)](../../pt-BR/porting/index.md)

If the same source prints rounds on one system and stays silent on another,
start with the smallest question: can a user thread print anything at all?
Add one service at a time. The point of the board contract is to let the
application ask for a result without learning a peripheral's registers.
It is a source-level agreement; rebuild for each target.

## Establish output and time

Start with `silicon_baseline`. It starts the `console` profile with
`ulmk_device_manager_init(info)`, creates a user thread and prints a
greeting followed by `SILICON_BASELINE: PASS`. It does not need the board
timer. Once this works, use the `ping_pong` root to exercise the combined
startup path.

| Application need | What the BSP must supply |
| --- | --- |
| Start services from the root | `ping_pong` uses `board_services_init(info)`. Device profiles use `ulmk_device_manager_init(info)` instead. |
| Print | `board_console_puts` and `board_console_putc` send output to the console server. LVGL and the IPC mesh also use `board_console_printf`. |
| Wait | `board_timer_start(info)` prepares timekeeping; `board_timer_sleep_us(us)` blocks the caller. The unit of the argument does not guarantee microsecond resolution. |
| Measure an interval | `board_timer_now_ticks()` reads a running counter; `board_timer_ticks_to_ns(delta)` converts a difference using its frequency. |
| Advance the UI | On Linum the LVGL clock asks the root for milliseconds over IPC. Only the root reads TIM2. |

Console output and sleep alone do not qualify a clock for measurement.
For instance, the tutorial's `qemu_tc3xx` sleep works but its tick reader
returns zero. RISC-V virt reads CLINT `mtime`. The stress program also
needs clock definitions, linker symbols and `ulmk_board_hil_mark`. Check the
selected case for extra hooks, interrupt sources or memory resources.

For a timer based on a hardware compare, start its server from the root.
The client sends the duration and blocks. The server arms the compare,
waits for an interrupt notification, clears the device condition,
acknowledges the interrupt and replies. A notification carries event bits,
not an entire request. If kernel sleep already provides the required
resolution, use it directly. Neither design needs a spin delay.

## Select devices for the image

Keep `../ulmk_userspace_drivers` alongside `ulmk_apps`. It supplies one
external component for discovery, typed clients and servers. Silicon tests
select `base` except `silicon_baseline` and `silicon_irq_stress`, which
select `console` to leave the timer free. The ESP32-P4 BSP was
retired; the graphics examples target Linum with SDRAM.

1. Declare `REQUIRES ulmk_userspace_drivers` and set the profile. The names
   refer to nodes under `/ulmk-devices` in the board DTS:

<!-- example: display_hello/CMakeLists.txt -->
```cmake
ulmk_component_register(
	NAME         display_hello
	ENABLED      OFF
	SOURCES
		src/root_thread.c
	REQUIRES     ulmk_userspace_drivers
	ROOT_THREAD
)
set_property(GLOBAL PROPERTY ULMK_DEVICES_display_hello screen0)
```

2. Call `ulmk_device_manager_init(info)` once from root. Check for `ULMK_OK`
   before starting workers. Do not repeat a partial startup or initialize
   the panel separately.
3. Each consumer calls `ulmk_device_open(path, &dev)` with its own reference.
   For PURE this is a lookup in a static registry without IPC. Check success
   before using the typed client, which calls the real server endpoint.
   See `<ulmk_device.h>`, `<ulmk/screen.h>` and `<ulmk/input.h>`.

| Application | Profile and use |
|---|---|
| `display_hello` | `screen0`: open `/dev/screen0`, map SDRAM, fill the back buffer and present it. |
| `display_touch` | `input0`: read touch events from `/dev/input0` without starting the display. |
| `lvgl_benchmark` | `screen0 input0`: give the rendering thread `ULMK_CAP_MAP_SHARED` and the SDRAM resource at creation. No register access is needed. |

## Check the picture in memory

Map SDRAM once with `ulmk_screen_map` **in the drawing thread**. Check
for `ULMK_OK` before using either framebuffer. The mapping also covers the
LVGL heap. Opening a path is not a grant. Keep the two RGB565 buffers
disjoint from the heap. Only draw into the back buffer.

<!-- example: lvgl_benchmark/src/port_disp.c#map -->
```c
int port_disp_map(void)
{
	int rc = ulmk_device_open("/dev/screen0", &screen);

	return rc == ULMK_OK ? ulmk_screen_map(&screen, &buffers) : rc;
}
```

In DIRECT mode, only the last flush presents the frame. Pass the current
and previous dirty areas to `ulmk_screen_present_rects()` because LVGL
copies the previous changes into the other buffer. Convert inclusive
bounds to extents: `x2 - x1 + 1` and `y2 - y1 + 1`. An invalid area or
more than 32 areas in a frame forces a full update for that frame and the
next. The server handles cache maintenance and the synchronized switch.
On failure stop drawing: which buffer the panel is reading may be unknown.

## Test the generic DM independently

Build `silicon_device_manager` as its own root. It uses the optional custom
protocol and dynamic registration in `ulmk_userspace_drivers/manager/`.
Its simulated servers implement echo, display and input. The 8-byte echo
fits inline; the 48-byte transfer exercises a memory grant. A pass does
not validate physical hardware.

Next: [Choose the checks for this port](../reference/index.md).

## Reference

- [silicon_baseline](../../../silicon/silicon_baseline/src/root_thread.c) · [ping_pong root](../../../ping_pong/src/root_thread.c)
- [LVGL clock](../../../lvgl_benchmark/src/port_tick.c) · [stress](../../../silicon/silicon_stress/src/root_thread.c)
- [display_hello](../../../display_hello/src/root_thread.c) · [display_touch](../../../display_touch/src/root_thread.c) · [lvgl_benchmark](../../../lvgl_benchmark/src/root_thread.c)
- [Registration](../../../display_hello/CMakeLists.txt) · [lv_conf.h](../../../lvgl_benchmark/lv_conf.h) · [DIRECT flush](../../../lvgl_benchmark/src/port_disp.c)
- [silicon_device_manager](../../../silicon/silicon_device_manager/CMakeLists.txt) · [simulated servers](../../../silicon/silicon_device_manager/src/root_thread.c)

