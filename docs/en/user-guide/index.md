# 3. From a line of text to a screen

[![Leia esta documentação em Português (Brasil)](../../assets/icons/pt-BR.svg)](../../pt-BR/user-guide/index.md)

A blank screen gives you less information than a silent terminal. Did the
program start? Can it reach the display? Does the touch sensor return
anything? Answer those questions separately before running an entire user
interface. Keep the serial console visible throughout.

## Pick one program at a time

The first example used an emulator. These examples need a target with
display and input services. The board support package (**BSP**) publishes
names for them. Opening `/dev/disp0` asks for a connection to the first
display, much as opening a contact gives you a way to reach someone.
These names belong to the embedded system, not your host's `/dev`.

For the commands below, keep `ulmk_boards` beside `ulmk` and `ulmk_apps`.
Run on the host from `ulmk/`. The commands **build only**. Use the selected
BSP's flashing and serial instructions with the resulting ELF before moving
to the next example. Rebuilding for the same target replaces that file.
Without a kit, you can follow the source links and predict the output.

## Show a solid color

```bash
python3 tools/dev.py build --board ../ulmk_boards/esp32p4_ev_function \
  --clean --no-components --component display_hello
```

Use `../build/ulipe-riscv-esp32p4_ev_function/ulmk`. In
[display_hello](../../../display_hello/src/root_thread.c), the root starts
services, registers devices, opens `/dev/disp0` and turns the display on.
It asks for the dimensions and the first **framebuffer**, the memory holding
one picture. It fills `width × height` consecutive 16-bit pixels with
`0x001F` and asks the driver to present the picture.

Expect `display_hello: PASS` and a blue field on a packed RGB565 panel.
The program then sleeps in a loop. `PASS` means the requests succeeded;
only looking at the panel checks what actually appeared. If the image is
skewed, compare the bytes between row starts (*stride*) with `2 × width`.
The example reads the stride but does not skip padding.

## Isolate touch input

```bash
python3 tools/dev.py build --board ../ulmk_boards/esp32p4_ev_function \
  --clean --no-components --component display_touch
```

[display_touch](../../../display_touch/src/root_thread.c) opens only
`/dev/input0` after registration. Look for `display_touch: ready`. Touch
the surface and lift your finger. The first complete event establishes the
state; subsequent changes print `press` or `release`. Holding still should
not flood the console. Each read is followed by a 20 ms sleep.
The program does not draw or print coordinates. A read with no event
is different from an event reporting a release.

## Put both together with LVGL

```bash
git -C ../ulmk_apps submodule update --init -- deps/lvgl
python3 tools/dev.py build --board ../ulmk_boards/witte_linum \
  --clean --no-components --component lvgl_benchmark
```

Here the ELF is `../build/ulipe-arm-witte_linum/ulmk`. The
[benchmark root](../../../lvgl_benchmark/src/root_thread.c) opens **both**
paths, even for unattended playback. It starts a dedicated rendering thread
with a 128 KiB stack. The thread calls `board_devices_map_fb()` because
access to memory in the root does not by itself give another thread access.

Follow the messages in [the scene loop](../../../lvgl_benchmark/src/app_benchmark.c):

- `lvgl benchmark boot` precedes registration. A failure here points to
  startup or device availability, before any drawing.
- `lvgl init ok` precedes display setup. `lvgl DIRECT … via /dev/disp0`
  means the port obtained two buffers. Expect a splash followed by the scenes.
- `lvgl bench DONE scenes=…` summarizes valid scenes, average frames per
  second and render/flush times. The event loop continues. Do not use
  `avg_cpu` as CPU utilization: the [idle callback](../../../lvgl_benchmark/src/port_tick.c)
  currently returns a fixed 100%.

**Exercise.** Suppose the color example works but LVGL prints
`open /dev/input0 failed`. Which example would you try next?
Use `display_touch` to isolate registration and input before investigating
the renderer. For a missing `lvgl.h`, check the [bundled dependency](../../../deps/README.md).

Next: [Follow the request into the code](../developer-guide/index.md).
