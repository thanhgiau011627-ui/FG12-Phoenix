# AGENTS.md — FG#12 Phoenix Kernel Guidelines

Architecture and layering rules: see [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Build & Architecture Rules
1. **Freestanding Environment**: Always compile and link with freestanding flags (`-ffreestanding -nostdlib -nostartfiles`). Never depend on a standard C library (`libc`) or host OS headers/runtime.
2. **No Floating-Point / NEON in Boot Stage**: On AArch64 always pass `-mgeneral-regs-only` (set in `arch/aarch64/arch.mk`) so the compiler does not emit FP/SIMD instructions before FP/NEON context and exception state are explicitly initialized.
3. **Warning-Free Code**: Keep all C and assembly source files clean under `-Wall -Wextra`. Resolve every compiler or linker warning before finishing a change.
4. **Verify Every Change**: Always run `make` and `make BOARD=phoenix` after modifying source files, headers, the linker script, or build configuration to confirm `build/qemu-virt/fg12.{elf,bin}` and `build/phoenix/fg12.{elf,bin}` build cleanly. Re-check that the ARM64 Image magic is still at offset 0x38 of the binary. For `kernel/` or `arch/` changes also run `make run` and check the QEMU banner.
5. **Repository Hygiene**: Never modify anything inside `.git/`. Keep generated artifacts confined to `build/` and never commit them.
6. **Respect the layers**: `kernel/` is portable C only: no inline assembly, no hardware addresses, no `#ifdef` on boards or architectures, and it reaches hardware only through `include/hal/arch.h` and `include/hal/board.h`. CPU-specific code goes in `arch/<ARCH>/`, board-specific code and addresses in `boards/<BOARD>/`. `make check-layers` (also run by `make`) must pass.
7. **Test the portable code**: after touching `kernel/` run `make test` (host, ASan/UBSan) and `make test-qemu`. A parser change needs a fixture in `tests/fixtures/` that fails without it.
8. **No stock firmware in git**: `stock/` (boot images, DTBs) stays git-ignored. Use `scripts/extract_stock.sh` to regenerate it and record only addresses and findings in `docs/hardware/`.
