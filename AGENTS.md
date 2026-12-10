# AGENTS.md — FG#12 Phoenix Kernel Guidelines

## Build & Architecture Rules
1. **Freestanding Environment**: Always compile and link with freestanding flags (`-ffreestanding -nostdlib -nostartfiles`). Never depend on a standard C library (`libc`) or host OS headers/runtime.
2. **No Floating-Point / NEON in Boot Stage**: Always pass `-mgeneral-regs-only` for kernel and boot code so the compiler does not emit FP/SIMD instructions before FP/NEON context and exception state are explicitly initialized.
3. **Warning-Free Code**: Keep all C and assembly source files clean under `-Wall -Wextra`. Resolve every compiler or linker warning before finishing a change.
4. **Verify Every Change**: Always run `make` after modifying source files, headers, the linker script, or build configuration to confirm `build/fg12.elf` and `build/fg12.bin` build cleanly.
5. **Repository Hygiene**: Never modify anything inside `.git/`. Keep generated artifacts confined to `build/`.
