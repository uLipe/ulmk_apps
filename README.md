# ulmk_apps

[![Leia esta documentação em Português (Brasil)](docs/assets/icons/pt-BR.svg)](README.pt-BR.md)

How can one part of a program wait for another without keeping the CPU busy?
In `ping_pong`, two threads take turns sending a
number and echoing it back. You can watch the rounds in a terminal, change
the timing and see exactly where the wait happens.

**[Run your first round](docs/en/getting-started/index.md)** with
Python 3.8+, Docker and a sibling checkout of [ulmk](https://github.com/uLipe/ulmk).
No kit or graphics library is needed.

The root starts board services and calls `ping_pong_init(info)` once.
Before either worker runs, the initializer creates their meeting point:

<!-- example: ping_pong/src/ping_pong.c#endpoint -->
```c
	if (g_init_attempted) {
		return ULMK_TID_INVALID;
	}
	g_init_attempted = 1;

	g_ep = ulmk_ep_create();
	if (g_ep == ULMK_EP_INVALID) {
		return ULMK_TID_INVALID;
	}
```

If creation fails, neither worker starts. The demo root ignores the
return value; in your own root, report a failed start instead of retrying
it. In QEMU, `ping_pong: round 1` followed by `ping_pong: round 2` shows
progress, not that the echo was correct.

## Before drawing the first pixel

For graphics, add `ulmk_boards`, `ulmk_userspace_drivers` and the LVGL
submodule for the benchmark. After the root starts the device profile,
the rendering thread opens SCREEN and maps its buffers:

<!-- example: lvgl_benchmark/src/port_disp.c#map -->
```c
int port_disp_map(void)
{
	int rc = ulmk_device_open("/dev/screen0", &screen);

	return rc == ULMK_OK ? ulmk_screen_map(&screen, &buffers) : rc;
}
```

<!-- example: lvgl_benchmark/src/root_thread.c#draw -->
```c
static void lvgl_bench_thread(void *arg)
{
	(void)arg;
	board_console_puts("lvgl_bench running\r\n");
	/* Both buffers and the LVGL allocator live in this one window. */
	if (port_disp_map() != ULMK_OK) {
		board_console_puts("lvgl: SDRAM map failed\r\n");
		ulmk_thread_exit();
	}
	app_benchmark_run();
	ulmk_thread_exit();
}
```

On success the benchmark can initialize LVGL; either failure stops the
worker before the first write. [Draw one blue frame without LVGL](docs/en/user-guide/index.md#show-a-solid-color)
to check the screen separately.

## Read the examples as a book

1. [Overview](docs/en/overview/index.md) — what starts an application?
2. [Getting started](docs/en/getting-started/index.md) — build, run and change `ping_pong`.
3. [User guide](docs/en/user-guide/index.md) — draw, read touch and run LVGL on Witte Linum.
4. [Developer guide](docs/en/developer-guide/index.md) — follow a message and design a reply.
5. [Porting](docs/en/porting/index.md) — select a device profile and use typed clients from `ulmk_userspace_drivers`.
6. [Reference](docs/en/reference/index.md) — choose a check and interpret timing reports.

Working with existing code? See the [FreeRTOS API subset](freertos/README.md)
and the [LVGL dependency](deps/README.md).

## Reference

[Ping and Pong](ping_pong/src/ping_pong.c) · [Screen mapping](lvgl_benchmark/src/port_disp.c) · [Rendering thread](lvgl_benchmark/src/root_thread.c)
