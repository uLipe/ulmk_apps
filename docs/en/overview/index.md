# 1. Who starts the application?

[![Leia esta documentação em Português (Brasil)](../../assets/icons/pt-BR.svg)](../../pt-BR/overview/index.md)

Imagine that you have to print a receipt only after someone acknowledges an
order. A shared flag will tell you when the answer is ready, but who checks
the flag, and what else could the processor be doing in the meantime?

In this book the order is a number and the receipt is a line in a terminal.
One **thread** (an independently scheduled path through the program) asks
another to return the number. The first can stop running until the second
answers. The kernel can give that time to other threads, or let the CPU idle.
This exchange of messages is a form of interprocess communication, or **IPC**.

## Start with the first thread

There is no application `main()`. The microkernel starts one privileged
userspace thread at `ulmk_root_thread(info)`. The argument describes the
system at boot. Read the three calls in order:

<!-- example: ping_pong/src/root_thread.c -->
```c
/* SPDX-License-Identifier: MIT */
/*
 * Root thread — ulmk_apps/ping_pong standalone IPC demo.
 */

#include <ulmk/microkernel.h>
#include <ping_pong.h>

void board_services_init(const ulmk_boot_info_t *info);

void ulmk_root_thread(const ulmk_boot_info_t *info)
{
	board_services_init(info);
	ping_pong_init(info);
	ulmk_thread_exit();
}
```

1. `board_services_init(info)` makes output and timed waits available.
2. `ping_pong_init(info)` creates the place where requests meet their
   receiver (an **endpoint**) and starts the two participants.
3. `ulmk_thread_exit()` ends this thread. It does not stop its children.
   That is why the program can keep printing after startup is over.

The workers use the public API. A **system call** asks the kernel to perform
an operation, such as putting a caller to sleep. A **capability** is permission
to perform a particular operation. Creating a thread and running ordinary
application logic need not carry the same permissions.

## Choose what goes into the executable

The top-level build discovers directories
with their own `CMakeLists.txt`. Discovery makes a **component** available;
it does not select it. The kernel build links the chosen components into a
single executable file (ELF). Select one application with `ROOT_THREAD` per
image. Libraries can accompany it without providing another entry point.

Compare `ping_pong` with `freertos`. The former supplies a program;
the latter lets a program use familiar task and queue calls. The
`silicon` collection goes one level deeper:
each child is a separate program that checks one aspect of the system.

## System map

An example layout. The services and memory regions depend on the configuration.

![How applications reach the kernel and board services](../../diagrams/apps_architecture.png)

[Draw.io source](../../diagrams/apps_architecture.drawio)

## Decide where a change belongs

Changing the number in the reply belongs here. Changing how a display
controller sends pixels belongs in its driver. Between them is an agreement
on what a request means. For example, `display_hello`
opens `/dev/screen0`, maps shared memory and paints a buffer. The SCREEN
client asks the display server to present it. The application never needs
the controller registers. For touch, the INPUT client supplies events.
Both clients come from `ulmk_userspace_drivers`; the board supplies the
hardware-specific implementation.

**Exercise.** Could `ping_pong` and `display_hello` run together just by
selecting both? Each registration sets `ROOT_THREAD`.
Both claim startup. To combine their behavior, one root must start the work
of both; adding a library does not have this conflict.

Next: [Run the first round](../getting-started/index.md).

## Reference

- [Startup](../../../ping_pong/src/root_thread.c) · [Discovery](../../../CMakeLists.txt) · [Silicon collection](../../../silicon/CMakeLists.txt)
- [Ping registration](../../../ping_pong/CMakeLists.txt) · [FreeRTOS library](../../../freertos/CMakeLists.txt)
- [Screen registration](../../../display_hello/CMakeLists.txt) · [Screen client application](../../../display_hello/src/root_thread.c)
