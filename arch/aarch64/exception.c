#include "exception.h"
#include "kernel/panic.h"

static const char *const vector_names[16] = {
    "EL1t Sync", "EL1t IRQ", "EL1t FIQ", "EL1t SError",
    "EL1h Sync", "EL1h IRQ", "EL1h FIQ", "EL1h SError",
    "EL0 (64) Sync", "EL0 (64) IRQ", "EL0 (64) FIQ", "EL0 (64) SError",
    "EL0 (32) Sync", "EL0 (32) IRQ", "EL0 (32) FIQ", "EL0 (32) SError"
};

/* Called from the vector table in vectors.S; translates the AArch64 frame
 * into the architecture-neutral form the kernel understands. */
void arch_exception_handler(struct exception_frame *frame, uint64_t type)
{
    struct fault_info info = {
        .kind       = (type < 16U) ? vector_names[type] : "unknown vector",
        .pc         = frame->elr,
        .syndrome   = frame->esr,
        .fault_addr = frame->far,
        .cpu_state  = frame->spsr,
        .sp         = frame->sp,
    };

    kernel_panic(&info);
}
