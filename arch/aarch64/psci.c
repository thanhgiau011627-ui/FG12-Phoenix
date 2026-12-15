#include "hal/arch.h"

/* Standard PSCI function IDs */
#define PSCI_0_2_FN_SYSTEM_OFF      0x84000008U
#define PSCI_0_2_FN_SYSTEM_RESET    0x84000009U

static _Noreturn void psci_call_noreturn(uint64_t fn)
{
    register uint64_t x0 __asm__("x0") = fn;

    __asm__ volatile("smc #0" : "+r"(x0) : : "x1", "x2", "x3");
    arch_halt();   /* PSCI must not return; park if the call was ignored */
}

_Noreturn void arch_reboot(void)
{
    psci_call_noreturn(PSCI_0_2_FN_SYSTEM_RESET);
}

_Noreturn void arch_poweroff(void)
{
    psci_call_noreturn(PSCI_0_2_FN_SYSTEM_OFF);
}
