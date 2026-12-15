#include "hal/board.h"
#include "platform.h"
#include "uart_pl011.h"

const char *board_name(void)
{
    return PLAT_NAME;
}

uintptr_t board_ram_base(void)
{
    return PLAT_RAM_BASE;
}

int board_init(void)
{
    uart_init();
    return 0;
}

void board_putc(char c)
{
    uart_putc(c);
}

/* The UART already carries everything; no extra signalling channel. */
void board_signal_boot(const struct boot_report *report)
{
    (void)report;
}

/* kernel_panic() halts after printing over the UART. */
void board_fault(void)
{
}
