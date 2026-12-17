# AArch64 architecture description, included by the top-level Makefile.
#
# CROSS_COMPILE : toolchain prefix (CROSS= is accepted for backward compatibility)
# ARCH_CFLAGS   : flags every layer must be built with
# ARCH_FILES    : sources in arch/aarch64/
# ARCH_LDSCRIPT : linker script (expects --defsym=LOAD_ADDR=...)

CROSS_COMPILE ?= $(if $(CROSS),$(CROSS),aarch64-linux-gnu-)

# No FP/NEON before the boot code has set up FP state. -mstrict-align: until the
# MMU is on all RAM is Device memory, where an unaligned access faults.
ARCH_CFLAGS   := -mgeneral-regs-only -mstrict-align
ARCH_FILES    := boot.S vectors.S exception.c cpu.c timer.c psci.c
ARCH_LDSCRIPT := arch/aarch64/link.ld
