#ifndef FG12_HAL_BOARD_H
#define FG12_HAL_BOARD_H

/*
 * Board contract. Implemented once per board in boards/<BOARD>/. The kernel
 * learns everything board-specific through these functions and never sees a
 * register address.
 */

#include "types.h"

/* What kernel_main() knows at the end of early boot. */
struct boot_report {
    uint64_t dtb_addr;          /* pointer handed over by the bootloader */
    int      dtb_ok;            /* non-zero if the DTB header validated */
    unsigned privilege_level;   /* arch_privilege_level() at entry */
};

const char *board_name(void);

/* Lowest physical address of usable RAM; used to sanity-check pointers. */
uintptr_t board_ram_base(void);

/* Bring up whatever the board needs for output. Returns 0 on success. */
int board_init(void);

/* Console output. A no-op on boards that have no console. */
void board_putc(char c);

/*
 * Report the boot result to the outside world (UART banner is printed by the
 * kernel; this is for boards that need another channel, e.g. vibration).
 * May never return.
 */
void board_signal_boot(const struct boot_report *report);

/* Called by kernel_panic() after the fault was printed. May never return. */
void board_fault(void);

#endif /* FG12_HAL_BOARD_H */
