#include "hal/board.h"
#include "platform.h"
#include "usb_dwc3.h"

/* Opt-in polled USB CDC-ACM console (enable with -DPHOENIX_USB_CONSOLE=1). */
#ifndef PHOENIX_USB_CONSOLE
#define PHOENIX_USB_CONSOLE 0
#endif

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
#if PHOENIX_USB_CONSOLE
    return usb_dwc3_console_init();
#else
    return 0;
#endif
}

void board_putc(char c)
{
#if PHOENIX_USB_CONSOLE
    usb_dwc3_putc(c);
#else
    (void)c;
#endif
}
