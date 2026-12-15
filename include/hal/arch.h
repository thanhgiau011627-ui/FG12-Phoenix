#ifndef FG12_HAL_ARCH_H
#define FG12_HAL_ARCH_H

/*
 * Architecture contract. Implemented once per CPU architecture in
 * arch/<ARCH>/. The kernel and the boards may call these functions; neither
 * may contain architecture-specific assembly of its own.
 */

#include "types.h"

const char *arch_name(void);

/* Install exception vectors. First call made by kernel_main(). */
void arch_early_init(void);

/* Current privilege level (AArch64: exception level; RISC-V: mode). */
unsigned arch_privilege_level(void);

/* Free-running timer provided by the CPU core. */
uint64_t arch_timer_freq(void);
uint64_t arch_timer_count(void);
void arch_delay_us(uint64_t us);
void arch_delay_ms(uint32_t ms);

/* Memory / spin helpers. */
void arch_mb(void);          /* full system memory barrier */
void arch_cpu_relax(void);   /* hint used inside polling loops */

/* Never return. */
_Noreturn void arch_halt(void);
_Noreturn void arch_reboot(void);
_Noreturn void arch_poweroff(void);

#endif /* FG12_HAL_ARCH_H */
