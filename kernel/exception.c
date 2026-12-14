#include "exception.h"
#include "uart.h"
#include "timer.h"
#ifdef PLATFORM_PHOENIX
#include "spmi.h"
#include "power.h"
#endif

#ifndef PLATFORM_PHOENIX
static const char *vector_names[] = {
    "EL1t Sync", "EL1t IRQ", "EL1t FIQ", "EL1t SError",
    "EL1h Sync", "EL1h IRQ", "EL1h FIQ", "EL1h SError",
    "EL0 (64) Sync", "EL0 (64) IRQ", "EL0 (64) FIQ", "EL0 (64) SError",
    "EL0 (32) Sync", "EL0 (32) IRQ", "EL0 (32) FIQ", "EL0 (32) SError"
};
#endif

void exception_handler(struct exception_frame *frame, uint64_t type)
{
#ifndef PLATFORM_PHOENIX
    uart_puts("\n!!! EXCEPTION CAUGHT: ");
    if (type < 16) {
        uart_puts(vector_names[type]);
    } else {
        uart_put_hex(type);
    }
    uart_puts(" !!!\n");
    uart_puts("  ESR_EL1: 0x"); uart_put_hex(frame->esr);  uart_putc('\n');
    uart_puts("  ELR_EL1: 0x"); uart_put_hex(frame->elr);  uart_putc('\n');
    uart_puts("  FAR_EL1: 0x"); uart_put_hex(frame->far);  uart_putc('\n');
    uart_puts("  SPSR   : 0x"); uart_put_hex(frame->spsr); uart_putc('\n');
    uart_puts("  SP     : 0x"); uart_put_hex(frame->sp);   uart_putc('\n');

    for (;;) {
        __asm__ volatile("wfe");
    }
#else
    (void)frame;
    (void)type;

    /* Rapid SOS-style blink (5 fast flashes) for 3 cycles, then reset */
    for (int cycle = 0; cycle < 3; cycle++) {
        for (int i = 0; i < 5; i++) {
            pmic_flash_torch(1);
            timer_delay_ms(80U);
            pmic_flash_torch(0);
            timer_delay_ms(80U);
        }
        timer_delay_ms(1000U);
    }

    psci_system_reset();
#endif
}
