# FG#12 Phoenix — Architecture

This document defines the structure of the codebase and the rules that keep it
portable across CPU architectures and boards. It is normative: code that
violates the layering rules below should be rejected in review, and most
violations are rejected by the build (see [Enforcement](#7-enforcement)).

## 1. Scope and goals

FG#12 Phoenix is a bare-metal operating system written from scratch (no Linux,
no libc). The first target is the Xiaomi `phoenix` (Redmi K30 4G / POCO X2,
Snapdragon 730G / SM7150, AArch64); QEMU `virt` is the development target.

Goals:

- **One portable kernel.** Scheduling, memory management and the generic DTB
  logic exist once, in `kernel/`, and never mention a CPU or a board.
- **Cheap ports.** Adding a board is a new directory under `boards/`; adding a
  CPU architecture is a new directory under `arch/`. Neither requires editing
  `kernel/`.
- **Mechanical enforcement.** Layer boundaries are enforced by per-layer
  include paths and a static check, not by convention alone.

Non-goals (for now): POSIX compatibility, dynamic loading, a stable driver ABI.

## 2. Layering model

Three layers, plus one optional layer that is introduced only when needed
(see [section 9](#9-the-optional-soc-layer)):

```
            +----------------------------------------------+
            |  kernel/        portable C, no hardware      |
            +----------------------+-----------------------+
                                   |  calls only through
                      include/hal/arch.h   include/hal/board.h
                                   |
      +----------------------------+----------------------------+
      |                                                         |
+-----+----------------------+                  +---------------+----------+
| arch/<ARCH>/               |   board calls    | boards/<BOARD>/          |
| CPU: boot, vectors, traps, |<-----------------| MMIO map, peripheral and |
| core timer, barriers, PSCI |  arch_* helpers  | bus drivers, packaging   |
+----------------------------+                  +--------------------------+
                                  (optional)  soc/<SOC>/  — IP blocks shared by
                                  several boards of one SoC
```

Dependency rules:

| Layer | May include | May call | Must not |
|---|---|---|---|
| `kernel/` | `include/` only | `hal/arch.h`, `hal/board.h`, `kernel/*` | contain inline assembly, hardware addresses, `#ifdef` on a board/arch, or include `arch/`, `boards/`, `soc/` |
| `arch/<ARCH>/` | `include/`, its own directory | `kernel_panic()` (the single upward call, to deliver a fault) | know any board, SoC or MMIO address of a peripheral |
| `boards/<BOARD>/` | `include/`, its own directory, `soc/<SOC>/` | `hal/arch.h`, `hal/mmio.h`, SoC APIs | contain inline assembly, or include another board |
| `soc/<SOC>/` | `include/`, its own directory | `hal/arch.h`, `hal/mmio.h` | include anything from `boards/` |

What belongs where:

- **`arch/<ARCH>/`** — everything that is a property of the CPU core: reset
  entry and image header (`boot.S`), exception vector table (`vectors.S`), trap
  decoding (`exception.c`), the core-local timer, memory barriers, the
  power-control conduit (PSCI on ARM), and the linker script.
- **`boards/<BOARD>/`** — everything that is a property of the physical board:
  RAM base, MMIO addresses, bus and peripheral drivers (SPMI, PMIC, UART, LED,
  vibrator, framebuffer), the way the board reports status, and the script that
  packs a bootable image.
- **`kernel/`** — logic that is identical on every board: boot sequencing,
  console formatting, DTB validation and memory-map extraction (and, later, the physical
  memory manager, the scheduler).

## 3. Directory layout

```
arch/aarch64/
    arch.mk        toolchain prefix, ARCH_CFLAGS, ARCH_FILES, ARCH_LDSCRIPT
    boot.S         _start: ARM64 Image header, EL2->EL1, stack, BSS, kernel_main
    vectors.S      VBAR_EL1 table, register save, arch_early_init()
    exception.c    exception_frame -> struct fault_info -> kernel_panic()
    exception.h    exception_frame layout (private to arch/aarch64)
    cpu.c          arch_name, privilege level, barrier, cpu_relax, halt
    timer.c        CNTFRQ/CNTPCT, arch_delay_*
    psci.c         arch_reboot / arch_poweroff via PSCI SMC
    link.ld        linker script; load address comes from LOAD_ADDR

boards/phoenix/
    board.mk       BOARD_ARCHS, LOAD_ADDR, BOARD_FILES, BOARD_IMG, BOARD_DEFS
    platform.h     RAM base, framebuffer geometry (items marked VERIFY)
    board.c        board_name / board_ram_base / board_init / board_putc
    signal.c       vibration status reporting, fault signalling
    spmi.[ch]      SPMI PMIC Arbiter v5 (SoC IP block)
    pmic.[ch]      PM6150/PM6150L peripherals: REVID, vibrator, flash LED
    fb.[ch]        cont_splash framebuffer (disabled by default)
    mkimg.sh       packs build/phoenix/fg12_boot.img (Android boot image v2)

boards/qemu-virt/
    board.mk  platform.h  board.c  uart_pl011.[ch]  run.sh

kernel/          main.c  console.c  dtb.c  panic.c  fdt.c  memmap.c
                 kstring.c  compiler_rt.c
include/
    types.h      freestanding integer/size types
    hal/         arch.h  board.h  mmio.h      <- the contracts
    kernel/      console.h dtb.h panic.h fdt.h memmap.h kstring.h
tests/           test_fdt.c  qemu_boot.sh  fixtures/*.dts
scripts/         check_layers.sh  extract_stock.sh  analyze_dtb.py
docs/            ARCHITECTURE.md  ROADMAP.md  hardware/phoenix.dts-notes.md
```

## 4. Interface contracts

The two HAL headers are the only things `kernel/` knows about the machine.

### `hal/arch.h` — implemented by `arch/<ARCH>/`

| Function | Contract |
|---|---|
| `arch_name()` | Short architecture name, e.g. `"aarch64"`. |
| `arch_early_init()` | Install exception vectors. First call in `kernel_main()`. |
| `arch_privilege_level()` | Current privilege level (AArch64: exception level). |
| `arch_timer_freq/count()` | Free-running core timer: frequency in Hz and tick count. |
| `arch_delay_us/ms()` | Busy-wait on that timer. No interrupts required. |
| `arch_mb()` | Full system memory barrier. |
| `arch_cpu_relax()` | Hint to use inside polling loops. |
| `arch_halt()` | Park the CPU forever. Never returns. |
| `arch_reboot()`, `arch_poweroff()` | Platform power transitions. Never return. |

### `hal/board.h` — implemented by `boards/<BOARD>/`

| Function | Contract |
|---|---|
| `board_name()` | Board identifier string. |
| `board_ram_base()` | Lowest usable physical RAM address (pointer sanity checks). |
| `board_init()` | Bring up output devices. Returns 0 on success. |
| `board_putc()` | Console output. Must be a no-op on boards without a console. |
| `board_signal_boot(report)` | Report boot status through a board-specific channel. May never return (e.g. a vibration loop). Boards with a console just return. |
| `board_fault()` | Called by `kernel_panic()` after the fault text was printed. May reboot instead of returning. |

`struct boot_report` (defined in `hal/board.h`) carries the DTB pointer, the
DTB validation result and the privilege level from the kernel to the board.

### `kernel/panic.h` — fault delivery

An architecture decodes its own trap frame into the neutral `struct
fault_info` (`pc`, `syndrome`, `fault_addr`, `cpu_state`, `sp`) and calls
`kernel_panic()`. The kernel prints it via `board_putc()`, calls
`board_fault()`, then `arch_halt()`. The kernel never learns what an `ESR` is.

### `hal/mmio.h`

`mmio_read32/write32` for board and SoC drivers. Not for `kernel/`.

## 5. Boot flow

1. The bootloader (ABL on phoenix, QEMU on `virt`) loads the image at
   `LOAD_ADDR` and jumps to `_start` with the DTB pointer in `x0`. The
   64-byte ARM64 Image header (magic `ARM\x64` at offset `0x38`) makes the
   image acceptable to both.
2. `boot.S`: keep core 0 only, drop EL2 to EL1 if needed, set the stack, zero
   BSS, call `kernel_main(dtb)`.
3. `kernel_main()`: `arch_early_init()` → `board_init()` → validate the DTB →
   print the banner (a no-op on boards without a console) → read the memory
   map from the DTB and print it → `board_signal_boot()` → `arch_halt()`.
4. Any trap lands in `vectors.S` → `arch_exception_handler()` →
   `kernel_panic()`.

### Device tree and memory map

`kernel/fdt.c` reads exactly what early boot needs from the DTB the bootloader
passes in: `/memory` (RAM banks), the `/memreserve/` block and the children of
`/reserved-memory` that have a fixed `reg` (flags: `no-map`, `reusable`).
Regions placed dynamically (a `size` but no `reg`) are ignored. `#address-cells`
and `#size-cells` of 1 or 2 are supported, and `/reserved-memory` uses its own,
not the root's. Nothing in the kernel knows a RAM address any more except the
sanity check `board_ram_base()`.

The parser assumes a hostile blob: all offsets and lengths are validated against
`totalsize` (limited to `FDT_MAX_SIZE`), nesting is bounded, and it reads single
bytes only, so it is safe before the MMU is on (RAM is Device memory until then,
where unaligned accesses fault; AArch64 is built with `-mstrict-align` for the
same reason). `kernel/compiler_rt.c` provides the `mem*` functions GCC may call
on its own.

## 6. Build system

```sh
make                         # BOARD=qemu-virt  -> build/qemu-virt/fg12.{elf,bin}
make BOARD=phoenix           #                  -> build/phoenix/fg12.{elf,bin}
make run                     # run the QEMU build
make img                     # BOARD defaults to phoenix; packs build/phoenix/fg12_boot.img
make check-layers
make test                    # host unit tests (needs dtc)
make test-qemu               # boot QEMU with several RAM sizes, check the memory map
```

| Variable | Meaning |
|---|---|
| `BOARD` | Directory under `boards/`. Default `qemu-virt` (`phoenix` when the goal is `img`). `PLATFORM=` is accepted but deprecated. |
| `ARCH` | Directory under `arch/`. Default: first entry of the board's `BOARD_ARCHS`. A board that does not list the architecture is rejected. |
| `SOC` | Optional; normally set inside `boards/<BOARD>/board.mk`. |
| `CROSS_COMPILE` | Toolchain prefix; the default comes from `arch/<ARCH>/arch.mk` (`CROSS=` still works). |

Each board provides `board.mk` (`BOARD_ARCHS`, `LOAD_ADDR`, `BOARD_FILES`,
optional `BOARD_DEFS`, `BOARD_IMG`, `BOARD_RUN`); each architecture provides
`arch.mk` (`CROSS_COMPILE`, `ARCH_CFLAGS`, `ARCH_FILES`, `ARCH_LDSCRIPT`).
Output goes to `build/<board>/`, so several boards can be built side by side.
Header dependencies are tracked (`-MMD -MP`).

## 7. Enforcement

1. **Include paths.** Each layer is compiled with only the include paths it is
   allowed to see (`kernel/` gets `-Iinclude` and nothing else), so an illegal
   `#include` fails to compile.
2. **`scripts/check_layers.sh`** (run by `make`, and standalone via
   `make check-layers`) rejects, in `kernel/`, `include/kernel/`, `include/hal/`
   and `include/types.h`: inline assembly, `0x` literals of six or more hex
   digits, references to `arch/ boards/ soc/` paths and board-name macros; and,
   in `arch/` and `soc/`, includes of board code. A literal that is a format
   constant rather than an address (e.g. the FDT magic) is exempted with a
   `LAYER_OK: <reason>` comment on the same line.
3. **Warning-free** under `-Wall -Wextra` for every board.
4. **Tests.** `make test` compiles `kernel/fdt.c` for the host with ASan/UBSan
   and runs it on DTBs built from `tests/fixtures/*.dts`, including every
   single-byte corruption of a valid blob. `make test-qemu` boots the real
   kernel with 256 MiB, 512 MiB and 1 GiB of RAM and checks the printed map.

## 8. Adding a port

**New board** (same CPU architecture):

1. Create `boards/<name>/` with `board.mk`, `platform.h`, `board.c` and the
   drivers it needs. Implement every function in `hal/board.h`.
2. Set `BOARD_ARCHS`, `LOAD_ADDR` and `BOARD_FILES` in `board.mk`; add
   `BOARD_IMG` / `BOARD_RUN` if the board can be packaged or emulated.
3. `make BOARD=<name>` — no change to `kernel/` or `arch/`.

**New CPU architecture:**

1. Create `arch/<name>/` with `arch.mk`, the entry code, trap handling, a
   timer, power control and a linker script. Implement every function in
   `hal/arch.h`; translate the trap frame into `struct fault_info`.
2. Add `<name>` to `BOARD_ARCHS` of each board that has such a CPU
   (e.g. `riscv64` with `CROSS_COMPILE ?= riscv64-unknown-elf-` and
   `-march=rv64imac -mabi=lp64 -mcmodel=medany`).
3. `make BOARD=<board> ARCH=<name>`.

## 9. The optional SoC layer

**Is splitting `soc/` out later cheap? Yes — by design, and it was verified.**
The Makefile already understands an optional `SOC` variable, and the code is
already partitioned along the SoC/board line, so extraction is a file move,
not a redesign.

*What is SoC and what is board.* An IP block that lives at a fixed address
inside the SoC and behaves the same on every board using it (PMIC arbiter,
interrupt controller, MMIO timer, UART core, pin controller) is SoC. A decision
that the board designer made (which PMIC regulator drives the vibrator, which
peripheral is the console, how much RAM, which bootloader format) is board.
On phoenix today, `spmi.[ch]` is SoC; `pmic.[ch]`, `signal.c`, `fb.[ch]`,
`board.c` and `platform.h` are board wiring.

*When to extract.* When a second board built on the same SoC appears, or when a
driver would otherwise be copied between boards. Not before: with one board the
extra directory is only indirection.

*How to extract (SM7150 example).*

```sh
mkdir -p soc/sm7150
git mv boards/phoenix/spmi.c boards/phoenix/spmi.h soc/sm7150/
echo 'SOC_FILES := spmi.c'  > soc/sm7150/soc.mk
# boards/phoenix/board.mk: drop spmi.c from BOARD_FILES and add
#   SOC := sm7150
```

The Makefile then compiles `soc/sm7150/*` with `-Iinclude -Isoc/sm7150`, and
gives the board objects `-Isoc/sm7150` as well, so `#include "spmi.h"` in
`pmic.c` keeps working. This exact change was built and passed
`check_layers.sh` on a scratch copy: two file moves, one new two-line file and
two edited lines in `board.mk`; no source file changed. Rules for the new
layer are in the table in [section 2](#2-layering-model): a SoC directory never
includes board code, and a board may use any SoC API.

Keep one habit from now on, so the extraction stays mechanical: **do not let a
SoC-level file include a board-level header** (`platform.h`, `pmic.h`), and pass
board-specific values (SIDs, addresses chosen by the board) in as arguments.

## 10. Conventions

- Freestanding build: `-ffreestanding -nostdlib -nostartfiles`; no libc.
- `-mgeneral-regs-only` on AArch64 until FP/NEON state is explicitly set up.
- Every change must keep `make` and `make BOARD=phoenix` warning-free, and the
  ARM64 Image magic at offset `0x38` of the binary intact.
- Generated files live in `build/` only and are never committed.
- Boot images are tested with `fastboot boot` (RAM only), never flashed.

## 11. Status and known gaps

- Verified on real phoenix hardware: the image is accepted by ABL, `kernel_main`
  runs at EL1, the DTB pointer validates, SPMI reads and writes work, and the
  vibration status pattern is reported (short, long, short-short).
- Unverified: framebuffer address/stride (`VERIFY` in `boards/phoenix/platform.h`),
  the PM6150L flash-LED register map (the torch has never lit; it is used only
  by `board_fault()`), and the `reserved-memory` map.
- Known gap — returning to fastboot automatically. Tried on hardware:
  writing the PM6150 PON `SOFT_RB_SPARE` register (SID 0, `0x088F`) powers the
  device off, even when the old value is written back; writing the bootloader
  magic to IMEM `restart_reason` (`0x146aa65c`) succeeds but ABL ignores it, so a
  PSCI reset does not stop in fastboot. Both experiments are opt-in
  (`PHOENIX_PON_EXPERIMENT`, `PHOENIX_IMEM_EXPERIMENT`, `PHOENIX_FASTBOOT_AFTER_MS`
  in `boards/phoenix/signal.c`); the supported way back is Vol- + Power.
- Not implemented yet: MMU/caches, GICv3 and timer interrupts,
  watchdog handling, SMP via PSCI `CPU_ON`, a console for the phone (USB
  gadget serial is the intended route), memory manager, scheduler.
  See [ROADMAP.md](ROADMAP.md).
