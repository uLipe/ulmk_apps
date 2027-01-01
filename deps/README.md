# Where the graphical example gets LVGL

[![Leia esta documentação em Português (Brasil)](../docs/assets/icons/pt-BR.svg)](README.pt-BR.md)

The benchmark needs a graphics library to lay out the screen and paint
pixels. The submodule configuration in `.gitmodules` points to LVGL.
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

The benchmark build selects library sources, excludes upstream drivers and
several optional codecs, and substitutes a local benchmark implementation
for the upstream file. Start with `lv_conf.h` for color depth and heap
settings. Display, input and clock integrations live outside the library.

The input callback drains `ulmk_input_read()` until `ULMK_INPUT_SYNC`.
Only a return of `1` makes `event` usable; X, Y and the touch key must
stay together until that sync:

<!-- example: lvgl_benchmark/src/port_indev.c#pointer -->
```c
static ulmk_input_t input;

static void indev_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
	static lv_point_t point;
	static lv_indev_state_t state = LV_INDEV_STATE_RELEASED;
	ulmk_input_event_t event;
	lv_point_t next = point;
	lv_indev_state_t next_state = state;
	int rc;

	(void)indev;
	while ((rc = ulmk_input_read(&input, &event)) == 1) {
		if (event.type == ULMK_INPUT_SYNC) {
			point = next;
			state = next_state;
			break;
		}
		if (event.type == ULMK_INPUT_ABS && event.code == ULMK_INPUT_ABS_X) {
			next.x = event.value;
		} else if (event.type == ULMK_INPUT_ABS && event.code == ULMK_INPUT_ABS_Y) {
			next.y = event.value;
		} else if (event.type == ULMK_INPUT_KEY && event.code == ULMK_INPUT_KEY_TOUCH) {
			next_state = event.value ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
		}
	}
	if (rc < 0) {
		board_console_printf("lvgl: touch err=%d\r\n", rc);
	}
	data->point = point;
	data->state = state;
}
```

**Exercise.** Where would you look if a press appears at the wrong
coordinates? Compare `event.value` for `ULMK_INPUT_ABS_X` and
`ULMK_INPUT_ABS_Y` with the LVGL pointer position after `ULMK_INPUT_SYNC`.
Check that `ulmk_input_read` returned `1` before using `x` and `y`.
There is no `touch_poll()`.

Next: [Run the display and touch examples](../docs/en/user-guide/index.md).

## Reference

- [Submodule](../.gitmodules) · [Benchmark build](../lvgl_benchmark/CMakeLists.txt) · [lv_conf.h](../lvgl_benchmark/lv_conf.h)
- [Local benchmark](../lvgl_benchmark/demos/lv_demo_benchmark.c)
- [Display](../lvgl_benchmark/src/port_disp.c) · [Input](../lvgl_benchmark/src/port_indev.c) · [Clock](../lvgl_benchmark/src/port_tick.c)

