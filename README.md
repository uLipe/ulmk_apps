# ulmk_apps

[![Leia esta documentação em Português (Brasil)](docs/assets/icons/pt-BR.svg)](README.pt-BR.md)

How can one part of a program wait for another without keeping the CPU busy?
In [ping_pong](ping_pong/src/ping_pong.c), two threads take turns sending a
number and echoing it back. You can watch the rounds in a terminal, change
the timing and see exactly where the wait happens.

**[Run your first round](docs/en/getting-started/index.md)** with
Python, Docker and a sibling checkout of [ulmk](https://github.com/uLipe/ulmk).

## Read the examples as a book

1. [Overview](docs/en/overview/index.md) — what starts an application?
2. [Getting started](docs/en/getting-started/index.md) — build, run and change `ping_pong`.
3. [User guide](docs/en/user-guide/index.md) — draw, read touch and run LVGL on Witte Linum.
4. [Developer guide](docs/en/developer-guide/index.md) — follow a message and design a reply.
5. [Porting](docs/en/porting/index.md) — select a device profile and use typed clients from `ulmk_userspace_drivers`.
6. [Reference](docs/en/reference/index.md) — choose a check and interpret timing reports.

Working with existing code? See the [FreeRTOS API subset](freertos/README.md)
and the [bundled LVGL sources](deps/README.md).
