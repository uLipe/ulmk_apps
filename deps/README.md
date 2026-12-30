# Where the graphical example gets LVGL

[![Leia esta documentação em Português (Brasil)](../docs/assets/icons/pt-BR.svg)](README.pt-BR.md)

The benchmark needs a graphics library to lay out the screen and paint
pixels. The [submodule configuration](../.gitmodules) points to LVGL.
Git records a specific revision, not a copy of its files. You don't need
this dependency for `ping_pong`.

## Fetch the version used by the example

The development container mounts the application and board trees separately.
A symbolic link into a board's `deps` directory may work on the host and
break in the container. Even if your board has LVGL, the benchmark looks
in `ulmk_apps/deps/lvgl`. From `ulmk_apps/` on the host, run:

```sh
git submodule update --init -- deps/lvgl
git submodule status -- deps/lvgl
```

If CMake reports `LVGL submodule missing`, check for `deps/lvgl/lvgl.h`.
A leading `-` in the status means the submodule is not initialized; `+`
means the checked-out revision differs from the one recorded by the project.
The pinned library is LVGL 9.5.0. See `lv_version.h` and `LICENCE.txt` in
the submodule for its version and license.

## Find the part you want to change

The [benchmark build](../lvgl_benchmark/CMakeLists.txt) selects library
sources, excludes upstream drivers and several optional codecs, and
substitutes a [local benchmark implementation](../lvgl_benchmark/demos/lv_demo_benchmark.c)
for the upstream file. Start with [lv_conf.h](../lvgl_benchmark/lv_conf.h)
for color depth and heap settings. The [display](../lvgl_benchmark/src/port_disp.c),
[input](../lvgl_benchmark/src/port_indev.c) and [clock](../lvgl_benchmark/src/port_tick.c)
integrations live outside the library.

**Exercise.** Where would you look if a press appears at the wrong
coordinates? Compare the coordinates from `touch_poll()` with the LVGL
pointer position. Check that the return value is `1` before using `x` and `y`.

Next: [Run the display and touch examples](../docs/en/user-guide/index.md).
