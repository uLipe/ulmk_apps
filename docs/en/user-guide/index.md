# 3. From a line of text to a screen

[![Leia esta documentação em Português (Brasil)](../../assets/icons/pt-BR.svg)](../../pt-BR/user-guide/index.md)

A blank screen gives you less information than a silent terminal. Did the
program start? Can it reach the display? Does the touch sensor return
anything? Answer those questions separately before running an entire user
interface. Keep the RTT console visible throughout.

## Pick one program at a time

These examples target **Witte Linum**. Run the commands from `ulmk/`, with
`ulmk_boards` and `ulmk_apps` alongside it. Follow the Linum BSP instructions
for dependencies, flashing and J-Link RTT channel 0. The commands **only build**;
each replaces `../build/ulipe-arm-witte_linum/ulmk`. Flash the matching ELF
before rebuilding. The observations below are checks to make on a kit, not
results of a hardware run.

## Show a solid color

```bash
python3 tools/dev.py build --board ../ulmk_boards/witte_linum \
  --clean --no-components --component display_hello
```

[display_hello](../../../display_hello/src/root_thread.c) calls
`board_panel_init(info, BOARD_PANEL_DISPLAY)` to start the display and
backlight without touch. The root maps SDRAM with `display_fb_base()`.
LTDC initially scans buffer 0, so the program fills `display_fb(1u)` with
`DISPLAY_W × DISPLAY_H` blue RGB565 pixels (`0x001F`). It calls
`display_present(pixels)` before exiting.

Look for `display_hello: PASS` **and** a blue field. The message confirms
successful calls, not what appeared on the panel. If mapping fails, check
`board_sdram_smoke` on the same kit before debugging rendering.

## Isolate touch input

```bash
python3 tools/dev.py build --board ../ulmk_boards/witte_linum \
  --clean --no-components --component display_touch
```

[display_touch](../../../display_touch/src/root_thread.c) selects only
`BOARD_PANEL_TOUCH`. The display and backlight stay off. After
`display_touch: ready`, press and release the panel. Expect an initial
state, then `press` and `release` only on changes. While released the
client blocks in `touch_wait(0u, 0u)` for the next falling edge. While
pressed it sleeps 20 ms between `touch_poll()` calls because the interrupt
does not report release. A negative result is an error, not a release.

## Put both together with LVGL

```bash
git -C ../ulmk_apps submodule update --init -- deps/lvgl
python3 tools/dev.py build --board ../ulmk_boards/witte_linum \
  --clean --no-components --component lvgl_benchmark
```

The [benchmark root](../../../lvgl_benchmark/src/root_thread.c) requests
`BOARD_PANEL_DISPLAY | BOARD_PANEL_TOUCH`. It serves the clock over IPC.
The rendering thread starts with a 128 KiB stack and permission to map
SDRAM, not controller registers. It maps both buffers and the LVGL heap
in one window before initializing LVGL.

Follow [the scene loop](../../../lvgl_benchmark/src/app_benchmark.c):

- `lvgl benchmark boot` follows successful panel startup.
- `lvgl init ok` precedes display and input port setup. Expect a splash
  followed by the scenes.
- `lvgl bench DONE scenes=…` summarizes valid scenes, average frames per
  second and render/flush times. The event loop continues. Do not use
  `avg_cpu` as CPU utilization: the [idle callback](../../../lvgl_benchmark/src/port_tick.c)
  currently returns a fixed 100%.

**Exercise.** If the blue frame works but combined startup fails, run
`display_touch` to isolate DMA, I2C and the sensor before debugging LVGL.
For a missing `lvgl.h`, check the [bundled dependency](../../../deps/README.md).

Next: [Follow the request into the code](../developer-guide/index.md).
