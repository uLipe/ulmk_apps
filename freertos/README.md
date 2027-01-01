# Reuse FreeRTOS task code on ulmk

[![Leia esta documentação em Português (Brasil)](../docs/assets/icons/pt-BR.svg)](README.pt-BR.md)

Suppose one task produces a sample and another waits for it. You may be able
to keep their semaphore calls. This MIT-licensed userspace library implements
a subset of the FreeRTOS V10+ API using ulmk threads and system calls. It
contains neither the FreeRTOS kernel nor a second scheduler. Check the
public headers before assuming an API exists.

## Start from the application root

1. Declare `REQUIRES freertos` in the application registration. A board
   demo that also starts the device profile, such as `freertos_sem_demo`
   on the TC275 Lite, adds `ulmk_userspace_drivers` to the same
   `REQUIRES` list. Only the application provides `ROOT_THREAD`. Initialize
   board services there, then call `freertos_ulmk_init()` once before
   creating objects or tasks.
2. Put zero-initialized static state used by the tasks, such as the semaphore
   handle, in `ULMK_PRIVATE` via `<ulmk/linker.h>`. Ordinary library `.bss`
   can land in kernel memory and cause a protection fault.
3. Create a binary semaphore and check for `NULL`. It starts empty.
   Create both tasks, checking `xTaskCreate()` for `pdPASS`. The caller
   needs driver privilege and `ULMK_CAP_SPAWN`. Tasks run as
   `ULMK_PRIV_DRIVER` on CPU0.
4. `vTaskStartScheduler()` and `vTaskEndScheduler()` change the shim's
   reported state only. ulmk is already scheduling. End startup with
   `ulmk_thread_exit()`; do not expect scheduler start to block.

## Follow the calls

| API | Implementation and consequences |
| --- | --- |
| Tasks and delays | A task becomes a thread. Deletion exits or kills it; suspend and resume use kernel calls. A higher FreeRTOS priority maps to a smaller ulmk number. Stack depth counts 32-bit words, with a 512-byte minimum. `vTaskDelay` uses `ulmk_sleep_ms`, even requesting 1 ms for zero ticks. |
| Task notifications | A notification, pending flag and value belong to each task. Only index zero is supported. |
| Semaphores and mutexes | A counter and a kernel notification let waiters sleep. Mutexes track ownership but lack priority inheritance. |
| Queues | Items are copied into a ring. Notifications wake waiters. Deleting a queue does not rewind the storage pool. |
| Software timers | Create, then start. The tick thread requests a 1 ms sleep at the default 1,000 Hz, increments the count read by `xTaskGetTickCount()` and calls expired timers in sequence. A slow callback delays the next tick and other callbacks. |

The defaults allow 8 tasks, 8 semaphore/mutex slots, 4 queues sharing
512 bytes of storage, and 4 timers. Kernel pools also matter. There is no
architecture port, `taskENTER_CRITICAL` or `FromISR` family. Do not rely
on queue and semaphore waiters being safe under concurrent multiple
producers on SMP.

For queues and semaphores, a wakeup means **check again**. Zero ticks
never blocks; `portMAX_DELAY` waits without a timeout. A finite wait
converts ticks to milliseconds on each retry. At 100 Hz, three ticks
request 30 ms. If a wakeup leaves the queue empty, the next wait requests
another 30 ms. This is not an end-to-end deadline. The mock tests exercise
that distinction and the separate task notification bit.

## Trace a binary semaphore

From `ulmk/` on the host with the sibling board repository, build the
TC275 Lite demo. Its `REQUIRES` lists `freertos ulmk_userspace_drivers`
because the image starts the `base` device profile.

```bash
python3 tools/dev.py build --board ../ulmk_boards/tc275_lite --clean \
  --no-components --component freertos_sem_demo
```

After loading the ELF according to the BSP instructions, expect
`freertos: Task A` followed by `freertos: Task B got sem` on the serial
console. A gives the semaphore and requests a 500 ms delay. B waits with
`portMAX_DELAY`. **Exercise:** what if A gives twice before B takes once?
A binary semaphore holds only one token; check the second give's result.
Use a counting semaphore when each occurrence must be counted.

Next: [Compare a semaphore with a request and reply](../docs/en/developer-guide/index.md).

## Reference

- [Library](CMakeLists.txt) · [Public headers](include/FreeRTOS.h) · [Defaults](include/FreeRTOSConfig.h)
- [Tasks](src/freertos_task.c) · [Notifications](include/task.h) · [Semaphores](src/freertos_semphr.c)
- [Queues](src/freertos_queue.c) · [Timers](src/freertos_timers.c) · [Tick thread](src/freertos_init.c)
- [Mock tests](../tests/queue.c)

