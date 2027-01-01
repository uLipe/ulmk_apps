# 2. Run your first round

[![Leia esta documentação em Português (Brasil)](../../assets/icons/pt-BR.svg)](../../pt-BR/getting-started/index.md)

Your first goal is to see two consecutive lines, then make the second
arrive sooner. You need no hardware. QEMU runs the embedded program and
shows its console in your terminal.

## Put the two projects side by side

Use Python 3.8 or newer and a running Docker installation that your account
can use. Keep this checkout named `ulmk_apps` beside
[ulmk](https://github.com/uLipe/ulmk), not inside it. The kernel repository
contains `tools/dev.py`, which brings the compiler and QEMU into a container.
It builds the image on first use, so allow time for downloads and compilation.

Start in `ulmk_apps/` on the **host**. Run this once and stay in `ulmk/`
for the rest of the commands in this book:

```bash
cd ../ulmk
python3 tools/dev.py components list
```

Look for `ping_pong`. If it is missing, check that `../ulmk_apps/ping_pong/CMakeLists.txt`
exists from here. The tool discovers the sibling by name and mounts it
read-only at `/ulmk_apps`. Edit the host checkout, not the container.

## Build, then run

```bash
python3 tools/dev.py build --board boards/qemu_tc3xx --clean \
  --no-components --component ping_pong
python3 tools/dev.py build qemu --board boards/qemu_tc3xx
```

The first command clears the selected target's build directory, ignores
the saved component selection and chooses only `ping_pong`.
Wait for `Build OK`. The host file is `../build/ulipe-tricore-qemu_tc3xx/ulmk`.
The second command runs that executable. With an existing ELF, `build qemu`
can skip compilation entirely, even if you edited a source file.

![Terminal showing successive ping_pong rounds while the two threads take turns](../../assets/animations/ping-pong.gif)

[Transcript](../../assets/animations/ping-pong.txt) · Recorded excerpt with edited pauses.

Look for these lines among any startup messages:

```text
ping_pong: round 1
ping_pong: round 2
ping_pong: round 3
```

The program repeats indefinitely. In an interactive QEMU terminal, press
**Ctrl+A**, release, then press **X** to quit the `-nographic` session.
If the launcher handles interrupts directly, **Ctrl+C** stops it.
There is no final `PASS` line.

## Explain the pause

In `ping_entry` and `pong_entry`, each
wait requests one second. Ping waits before asking, then Pong waits before
answering. Ping prints after the call returns. That accounts for two waits
before the first line. Ping also waits **after** printing, before going back
to the top of the loop. So there are three waits between later lines.
These are requested delays in the guest, not a stopwatch reading on the host.

## Make one prediction and one edit

In `../ulmk_apps/ping_pong/src/ping_pong.c`, find the period in microseconds:

<!-- example: ping_pong/src/ping_pong.c#period -->
```c
#define PING_PERIOD_US		1000000u
```

Replace `1000000u` with `250000u`.
What should change? Repeat **both** commands above. The first line now
follows about 500 ms of requested sleep and later lines are separated by
about 750 ms of sleep. The numbers should still start at 1. Restore the
original value when done and rebuild if you want the original image.

If a different program starts, check the board name in both commands and
the last successful build. If you see just one round, allow for all three
waits before diagnosing a hang.

Next: [Choose a graphical example](../user-guide/index.md).

## Reference

[Component registration](../../../ping_pong/CMakeLists.txt) · [Period and workers](../../../ping_pong/src/ping_pong.c)
