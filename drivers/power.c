#include "power.h"

void psci_system_reset(void)
{
    register uint64_t x0 __asm__("x0") = PSCI_0_2_FN_SYSTEM_RESET;
    __asm__ volatile("smc #0" : "+r"(x0) : : "x1", "x2", "x3");
    for (;;) {
        __asm__ volatile("wfi");
    }
}

void psci_system_off(void)
{
    register uint64_t x0 __asm__("x0") = PSCI_0_2_FN_SYSTEM_OFF;
    __asm__ volatile("smc #0" : "+r"(x0) : : "x1", "x2", "x3");
    for (;;) {
        __asm__ volatile("wfi");
    }
}
