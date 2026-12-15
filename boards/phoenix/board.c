#include "hal/board.h"
#include "platform.h"

const char *board_name(void)
{
    return PLAT_NAME;
}

uintptr_t board_ram_base(void)
{
    return PLAT_RAM_BASE;
}

/* Nothing to bring up: signalling devices are initialised on demand. */
int board_init(void)
{
    return 0;
}

/* No UART on a retail phone. kputs() output is discarded. */
void board_putc(char c)
{
    (void)c;
}
