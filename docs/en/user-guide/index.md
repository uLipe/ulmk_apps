# 3. From a line of text to a screen

[![Leia esta documentação em Português (Brasil)](../../assets/icons/pt-BR.svg)](../../pt-BR/user-guide/index.md)

A blank screen gives you less information than a silent terminal. Did the
program start? Can it reach the display? Does the touch sensor return
anything? Answer those questions separately before running an entire user
interface. Keep the RTT console visible throughout.

## Pick one program at a time

These examples target **Witte Linum**. Run the commands from `ulmk/`, with
`ulmk_boards`, `ulmk_apps` and `ulmk_userspace_drivers` alongside it.
Use Python 3 and Docker. Prepare the board headers and RTT first with
`../ulmk_boards/witte_linum/deps/fetch.sh`. Each root calls
`ulmk_device_manager_init(info)` once. Follow the Linum BSP instructions
for flashing and J-Link RTT channel 0. The build commands **do not flash**;
each replaces `../build/ulipe-arm-witte_linum/ulmk`. Flash the matching ELF
before rebuilding. The observations below are checks to make on a kit, not
results of a hardware run.

## Show a solid color

```bash
python3 tools/dev.py build --board ../ulmk_boards/witte_linum \
  --clean --no-components --component display_hello
```

`display_hello` selects `screen0` and its backlight dependency without
touch. In `display_hello/src/root_thread.c` the root is the only writer.
Opening the path identifies the device; mapping gives this thread access
to two RGB565 buffers. One pixel occupies two bytes. Only the **back**
buffer is safe to paint; the panel reads the other one.

<!-- example: display_hello/src/root_thread.c -->
```c
/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <ulmk/microkernel.h>
#include <ulmk/screen.h>
#include "board_console.h"

#define RGB565_BLUE	0x001Fu

void ulmk_root_thread(const ulmk_boot_info_t *info)
{
	ulmk_dev_t screen;
	ulmk_screen_buffers_t buffers;
	uint16_t *pixels;
	uint32_t i;
	int rc;

	if (ulmk_device_manager_init(info) != ULMK_OK) {
		ulmk_thread_exit();
	}
	board_console_puts("display_hello (ulmk_apps)\r\n");
	rc = ulmk_device_open("/dev/screen0", &screen);
	if (rc == ULMK_OK) {
		rc = ulmk_screen_map(&screen, &buffers);
	}
	if (rc != ULMK_OK) {
		board_console_printf("display map failed err=%d\r\n", rc);
		ulmk_thread_exit();
	}

	if (ulmk_screen_back(&screen, &buffers, &pixels) != ULMK_OK) {
		board_console_puts("display back buffer unavailable\r\n");
		ulmk_thread_exit();
	}
	for (i = 0u; i < buffers.frame_bytes / sizeof(*pixels); i++) {
		pixels[i] = RGB565_BLUE;
	}
	if (ulmk_screen_present(&screen) != ULMK_OK) {
		board_console_puts("disp present failed\r\n");
		ulmk_thread_exit();
	}
	board_console_puts("display_hello: PASS\r\n");
	ulmk_thread_exit();
}
```

For a second frame, keep the mapping and request the back buffer again
after presentation. Never keep writing through the previous pointer.
Serialize writers across the entire frame. On a failed presentation stop
using **both** buffers until the display has been restarted. The example
exits; restart the image to retry.

Look for `display_hello: PASS` **and** a blue field. The message confirms
successful calls, not what appeared on the panel. `display map failed`
covers both open and map: check the profile and path for `ULMK_ESRCH`,
DIRECT RGB565 support for `ULMK_ENOTSUP` and shared memory access for
`ULMK_ENOMEM`. Run `board_sdram_smoke` on the same kit before debugging
rendering. To check color order, change `0x001Fu` to `0xF800u`, rebuild
and reload: expect red with the same success line. Restore blue afterward.

## Isolate touch input

```bash
python3 tools/dev.py build --board ../ulmk_boards/witte_linum \
  --clean --no-components --component display_touch
```

`display_touch` selects only
`input0` and opens `/dev/input0`. The display and backlight stay off. After
`display_touch: ready`, press and release the panel. Expect an initial
state, then `press` and `release` only on changes. The client waits for
input while released and sleeps 20 ms between samples while pressed.
An error is not a release. Use a zero-initialized `ulmk_input_t` per
consumer. `ulmk_input_read` returns **one event** (`1`), no change (`0`)
or an error (negative). Only `1` makes `event` usable. Drain events up
to `ULMK_INPUT_SYNC` before reporting a change or waiting again.

<!-- example: display_touch/src/root_thread.c -->
```c
/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <ulmk/microkernel.h>
#include <ulmk/input.h>
#include "board_console.h"

#define TOUCH_SAMPLE_MS	20u

void ulmk_root_thread(const ulmk_boot_info_t *info)
{
	ulmk_input_t input = {0};
	ulmk_input_event_t event;
	int rc;
	int state = -1;
	int last_state = -1;

	if (ulmk_device_manager_init(info) != ULMK_OK) {
		ulmk_thread_exit();
	}
	rc = ulmk_device_open("/dev/input0", &input.dev);
	if (rc != ULMK_OK) {
		board_console_printf("touch open err=%d\r\n", rc);
		ulmk_thread_exit();
	}
	board_console_puts("display_touch: ready\r\n");
	rc = ulmk_input_read(&input, &event);
	while (rc >= 0) {
		if (rc == 1 && event.type != ULMK_INPUT_SYNC) {
			if (event.type == ULMK_INPUT_KEY && event.code == ULMK_INPUT_KEY_TOUCH) {
				state = event.value;
			}
			rc = ulmk_input_read(&input, &event);
			continue;
		}
		if (state != last_state) {
			last_state = state;
			board_console_puts(state ? "press\r\n" : "release\r\n");
		}
		if (!state) {
			rc = ulmk_input_wait(&input, &event, 0u);
			if (rc != ULMK_ESRCH) {
				continue;
			}
			/* A short contact may already be gone after wakeup. */
		} else {
			rc = ulmk_sleep_ms(TOUCH_SAMPLE_MS);
			if (rc != ULMK_OK) {
				break;
			}
		}
		rc = ulmk_input_read(&input, &event);
	}
	board_console_printf("touch sample err=%d\r\n", rc);
	ulmk_thread_exit();
}
```

The wait with `0u` has no deadline. Its first event belongs to the same
loop; do not discard it. A short tap may be gone by wakeup (`ULMK_ESRCH`):
sample again. Other errors end this demo. For coordinates, keep X, Y and
the touch key together as in the [LVGL callback](../../../deps/README.md#find-the-part-you-want-to-change).
When reusing a worker for another device, finish pending work and check
`ulmk_device_close(&input.dev)` before discarding its state.

## Put both together with LVGL

```bash
git -C ../ulmk_apps submodule update --init -- deps/lvgl
python3 tools/dev.py build --board ../ulmk_boards/witte_linum \
  --clean --no-components --component lvgl_benchmark
```

The benchmark root requests
`screen0 input0`. It serves the clock over IPC.
The rendering thread starts with a 128 KiB stack and permission to map
SDRAM, not controller registers. It maps both buffers and the LVGL heap
in one window before initializing LVGL.

Check the startup messages in order:

- `lvgl benchmark boot` follows successful panel startup.
- `lvgl init ok` precedes display and input port setup. Expect a splash
  followed by the scenes.
- `lvgl bench DONE scenes=…` summarizes valid scenes, average frames per
  second and render/flush times. The event loop continues. Do not use
  `avg_cpu` as CPU utilization: the idle callback
  currently returns a fixed 100%.

**Exercise.** If the blue frame works but combined startup fails, run
`display_touch` to isolate DMA, I2C and the sensor before debugging LVGL.
For a missing `lvgl.h`, check the [bundled dependency](../../../deps/README.md).

Next: [Follow the request into the code](../developer-guide/index.md).

## Reference

- [display_hello](../../../display_hello/src/root_thread.c) · [display_touch](../../../display_touch/src/root_thread.c)
- [Benchmark root](../../../lvgl_benchmark/src/root_thread.c) · [Scenes](../../../lvgl_benchmark/src/app_benchmark.c) · [Clock and idle](../../../lvgl_benchmark/src/port_tick.c)
