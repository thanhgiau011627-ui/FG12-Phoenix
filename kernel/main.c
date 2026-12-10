#include "types.h"
#include "uart.h"

void kernel_main(uint64_t dtb_addr)
{
    uint64_t current_el;

    uart_init();

    __asm__ volatile("mrs %0, CurrentEL" : "=r"(current_el));
    current_el = (current_el >> 2) & 0x3U;

    uart_puts("[FG#12] Phoenix Bare-Metal AArch64 Kernel Booted!\n");
    uart_puts("CurrentEL: ");
    uart_put_hex(current_el);
    uart_putc('\n');
    uart_puts("dtb_addr:  ");
    uart_put_hex(dtb_addr);
    uart_putc('\n');

    for (;;) {
        __asm__ volatile("wfe");
    }
}
