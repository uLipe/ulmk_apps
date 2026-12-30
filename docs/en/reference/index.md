# 6. Choose a check and read its report

[![Leia esta documentação em Português (Brasil)](../../assets/icons/pt-BR.svg)](../../pt-BR/reference/index.md)

Start with the question you need answered. Can the system print? Does a
blocked client wake up? How long does it wait? A **gate** is one program
run in one configuration with a specific acceptance condition. A pass
applies to that combination, not every build of the kernel.

## Test FreeRTOS and LVGL without a board

From `ulmk_apps/`, with sibling `ulmk/`, `ulmk_boards/` and `ulmk_userspace_drivers/` checkouts, the
dev image available and the LVGL submodule initialized, run:

```bash
docker run --rm -v "$PWD:/workspace/ulmk_apps:ro" \
  -v "$PWD/../ulmk_boards:/workspace/ulmk_boards:ro" \
  -v "$PWD/../ulmk_userspace_drivers:/workspace/ulmk_userspace_drivers:ro" \
  -v "$PWD/../ulmk:/workspace/ulmk:ro" -w /workspace/ulmk_apps/tests \
  ulipe-microkernel:dev make gen_config run
```

[FreeRTOS](../../../tests/queue.c) scripts notification wakeups and timeout
results. The [graphics tests](../../../tests/Makefile) generate Linum resources
from DTS and exercise panel startup and presentation: alternating
buffers, current and previous dirty areas, full-frame fallback and blanking.
The binaries run in `/tmp` in the container. They cannot confirm physical
cache coherency, IRQ delivery or panel output. Test the
[generic DM separately](../porting/index.md#test-the-generic-dm-independently).

## Find a case

The [collection](../../../silicon/CMakeLists.txt) registers each child under
its own component name. Each supplies a root thread; build one per image.
For a new system start with baseline, then e2e and unit, then stress and
timing. This is a diagnostic order, not a dependency between programs.

| Component and source | Question answered |
| --- | --- |
| [silicon_baseline](../../../silicon/silicon_baseline/src/root_thread.c) | Can the root start the console and a child print a greeting without the timer? |
| [silicon_e2e](../../../silicon/silicon_e2e/src/root_thread.c) | Do representative public calls work together from userspace? |
| [silicon_unit](../../../silicon/silicon_unit/src/root_thread.c) | Do thread, IPC, notification, memory, heap, IRQ and capability calls handle normal and invalid inputs without a kernel panic? |
| [silicon_stress](../../../silicon/silicon_stress/src/root_thread.c) | What are the memory footprint, switch and syscall times, and IPC throughput? Do sleep, heap exhaustion and isolation behave as expected? |
| [silicon_wcet](../../../silicon/silicon_wcet/src/root_thread.c) | Do selected kernel paths meet the sample policy below? |
| [silicon_cap_neg](../../../silicon/silicon_cap_neg/src/root_thread.c) | Are unauthorized operations denied while allowed controls work? Resource probes depend on the build. |
| [silicon_destroy_waiters](../../../silicon/silicon_destroy_waiters/src/root_thread.c) | Does destroying an endpoint or notification release waiting threads? |
| [silicon_fault_policy](../../../silicon/silicon_fault_policy/src/root_thread.c) | Does a forbidden write stop the offending worker, including a driver with all capabilities? |
| [silicon_ipc_pi](../../../silicon/silicon_ipc_pi/src/root_thread.c) | Does the server inherit the caller's higher priority and recover its own after replying? |
| [silicon_irq_stress](../../../silicon/silicon_irq_stress/src/root_thread.c) | Do repeated interrupts, out-of-order acknowledgments, rebinding and binding exhaustion behave correctly? |
| [silicon_kill_rendezvous](../../../silicon/silicon_kill_rendezvous/src/root_thread.c) | What happens if the server dies before replying, a queued client dies or a waiting server is replaced? |
| [silicon_mem_grant](../../../silicon/silicon_mem_grant/src/root_thread.c) | Can a peer read and write granted memory? Does revocation reach further grants and remove access? |
| [silicon_pool_exhaust](../../../silicon/silicon_pool_exhaust/src/root_thread.c) | Can threads, endpoints and notifications be allocated again after pressure and release? |
| [silicon_recv_or_notif_race](../../../silicon/silicon_recv_or_notif_race/src/root_thread.c) | Can a receiver wait for a message or event bits and leave a clean state when the two compete? |
| [silicon_device_manager](../../../silicon/silicon_device_manager/src/root_thread.c) | Do registration, open, inline and larger transfers, control and close work with the case's own echo, display and input servers? |
| [silicon_smp_smoke](../../../silicon/silicon_smp_smoke/src/root_thread.c) | On every secondary CPU, do placement, interrupt-driven wakeup, remote revoke and kill work? |
| [silicon_smp_ipc](../../../silicon/silicon_smp_ipc/src/root_thread.c) | Do all directed CPU pairs exchange replies, and what is the round-trip distribution with and without competition? |

Look for the uppercase component name followed by `: PASS` or `: FAIL`.
For instance, `silicon_unit` prints `pass=N fail=M` before `SILICON_UNIT: PASS`
or `SILICON_UNIT: FAIL`. A startup banner, an intermediate check, a timeout
or a `SKIP` is not a pass. Keep the report with the target and build options.

## Select a configuration

Run from `ulmk/` on the host. **UP** means one active CPU. **SMP** enables
multiple CPUs. On RISC-V virt the default protection uses PMP; `--enable-mmu`
selects Sv32 page translation on supported targets.

```bash
python3 tools/dev.py tests silicon --board boards/qemu_riscv_virt --list
python3 tools/dev.py tests silicon --board boards/qemu_riscv_virt --case silicon_unit
python3 tools/dev.py tests silicon --board boards/qemu_riscv_virt
python3 tools/dev.py tests silicon --board boards/qemu_riscv_virt --enable-smp --enable-mmu
python3 tools/dev.py tests silicon --board boards/qemu_riscv_virt_smp4 \
  --enable-smp --case silicon_smp_smoke
```

`--list` shows discovery, not eligibility. The QEMU runner builds each
eligible case separately, watches both final markers and defaults to
90 seconds per case (`--timeout`). The two `silicon_smp_*` cases require
SMP. The runner skips `silicon_device_manager` by policy even though the
case has test servers. It also skips `silicon_smp_ipc`, which needs a
physical timer; `sdk_suite/smp_ipc_mesh` in `ulmk` covers the QEMU mesh.
RISC-V virt uses CLINT MSIP for the IRQ case. Stress and WCET use
`-icount shift=0` to reduce host timing effects. WCET runs only in UP on
QEMU because the virtual counter is shared across CPUs.

On physical hardware, a hardware-in-the-loop (HIL) run also verifies the
image on the kit. With a sibling `ulmk_boards`, inspect the TC275 Lite
inventory without touching hardware:

```bash
bash ../ulmk_boards/tc275_lite/scripts/hil-silicon-regression.sh --list
```

There are 15 UP and 17 SMP gates, including WCET in both modes. For a
single case, the first command below builds the ELF. The second **flashes
the kit** and checks the result; use it only with the BSP's probe setup ready.

```bash
python3 tools/dev.py build --board ../ulmk_boards/tc275_lite \
  --clean --no-components --component silicon_unit
bash ../ulmk_boards/tc275_lite/scripts/hil-silicon-unit.sh \
  ../build/ulipe-tricore-tc275_lite/ulmk
```

## Interpret the WCET policy

Worst-case execution time (WCET) asks how long an operation could take in
the worst allowed circumstances. A sample maximum tells you only what
happened in those runs. The [WCET program](../../../silicon/silicon_wcet/src/root_thread.c)
is a regression check for variation, **not a proven time bound or a
measurement of algorithmic complexity**.

`dev.py` enables `ULMK_CONFIG_SYSCALL_WCET=1` for this case. Each measuring
thread binds its own slot with `ulmk_wcet_bind`. Under
`unit=cpu_cycles slot=kern_pure`, the sample is `end - begin - blocked`
inside the syscall router. The switch at trap exit lies outside this
interval. `blk` is the average recorded pause inside the interval, printed
when nonzero on rows that collect it. It is not the client's wait for a
reply. On QEMU with instruction counting, do not interpret the values as
silicon cycle costs.

Ordinary rows read `name min/avg/max [blk=average] o1=0|1`. The nominal
sample count is eight. `o1=1` means both extremes are within
`max(floor, trunc(avg × 10 / 100))` of the integer average. The default
floor is 2 ticks; `ULMK_BOARD_WCET_FLOOR_TICKS` can override it. Read the
printed `floor=`. At average zero, the maximum must not exceed the floor.
A failed row counts against the final result. Three rows need special care:

- `mem_map_size_o1` prints **three averages** for 64, 256 and 1,024 bytes.
  The last two are compared with the first using the first's tolerance.
- `irq_bind` repeats one sample and requires a positive delta. This avoids
  walking dynamic interrupt slots on TC275. It says nothing about spread.
- `thread_exit 0/0/0 o1=1` is a placeholder. The thread never returns to
  collect a sample.

## Measure the whole conversation

For end-to-end latency, use `silicon_smp_ipc` on 2–4 active CPUs. After
16 rounds per directed edge, CPU0 measures local and remote calls, idle
and under load from the last CPU. Each series discards 8 warmups and keeps
128 samples. `ipc_ticks` reports `min`, `p50`, `p99`, `max` and competing
calls (`bg`). Convert a value to microseconds with `ticks × 1000000 / hz`
using the startup frequency. The case checks progress, valid replies,
nonzero minimum and actual competition under load, not a fixed p99 limit.

**Exercise.** With average 100 and floor 2, `91/100/111` fails: the upper
limit is 110. Would `90/100/110` prove constant time? No. It passes this
sample rule; a complexity claim needs an argument about how work grows
with input size.

Next: [Return to the message exchange](../developer-guide/index.md) and
identify which waits an end-to-end measurement includes.

## Terms and maintenance

In the sibling kernel checkout, see `ulmk/docs/en/glossary/index.md` for
shared terms and `ulmk/docs/en/editorial/index.md` for instructions on
checking both languages with `tools/docs.py`.
