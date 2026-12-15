#include "hal/arch.h"

const char *arch_name(void)
{
    return "aarch64";
}

unsigned arch_privilege_level(void)
{
    uint64_t el;

    __asm__ volatile("mrs %0, CurrentEL" : "=r"(el));
    return (unsigned)((el >> 2) & 0x3U);
}

void arch_mb(void)
{
    __asm__ volatile("dsb sy" : : : "memory");
}

void arch_cpu_relax(void)
{
    __asm__ volatile("nop");
}

_Noreturn void arch_halt(void)
{
    for (;;) {
        __asm__ volatile("wfe");
    }
}
