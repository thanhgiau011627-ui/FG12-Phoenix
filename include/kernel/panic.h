#ifndef FG12_KERNEL_PANIC_H
#define FG12_KERNEL_PANIC_H

#include "types.h"

/* Architecture-neutral description of a fatal CPU fault. */
struct fault_info {
    const char *kind;       /* human-readable vector/trap name */
    uint64_t    pc;         /* faulting instruction */
    uint64_t    syndrome;   /* arch fault syndrome (AArch64: ESR) */
    uint64_t    fault_addr; /* faulting data address (AArch64: FAR) */
    uint64_t    cpu_state;  /* saved status (AArch64: SPSR) */
    uint64_t    sp;         /* stack pointer at the fault */
};

/* Print the fault, give the board a chance to signal it, then halt. */
_Noreturn void kernel_panic(const struct fault_info *info);

#endif /* FG12_KERNEL_PANIC_H */
