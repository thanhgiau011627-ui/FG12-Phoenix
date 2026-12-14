#include "types.h"
#include "platform.h"
#include "uart.h"
#include "fb.h"

#define FDT_MAGIC 0xd00dfeedU

static uint64_t read_current_el(void)
{
    uint64_t el;

    __asm__ volatile("mrs %0, CurrentEL" : "=r"(el));
    return (el >> 2) & 0x3U;
}

/* DTB is trusted only if the pointer is sane; a bad read with no exception
 * vectors installed would hang or reset the device. */
static int dtb_is_valid(uint64_t dtb_addr)
{
    if (dtb_addr < PLAT_RAM_BASE || (dtb_addr & 7U) != 0U) {
        return 0;
    }

    uint32_t raw = *(volatile uint32_t *)dtb_addr;
    uint32_t magic = __builtin_bswap32(raw);   /* FDT is big-endian */

    return magic == FDT_MAGIC;
}

#ifdef PLATFORM_PHOENIX
/*
 * Sign of life on real hardware, no font and no UART needed:
 *   row 0 : green bar        -> kernel_main() was reached
 *   row 1 : N white squares  -> CurrentEL = N (expect 1)
 *   row 2 : square           -> green = DTB magic OK, magenta = bad/missing
 */
static void show_sign_of_life(uint64_t el, int dtb_ok)
{
    const uint32_t sq = 96U, gap = 32U, x0 = 48U;

    fb_clear(FB_BLACK);
    fb_fill_rect(0, 0, PLAT_FB_WIDTH, 64, FB_GREEN);

    for (uint32_t i = 0; i < (uint32_t)el; i++) {
        fb_fill_rect(x0 + i * (sq + gap), 160, sq, sq, FB_WHITE);
    }

    fb_fill_rect(x0, 320, sq, sq, dtb_ok ? FB_GREEN : FB_MAGENTA);
}
#endif

void kernel_main(uint64_t dtb_addr)
{
    uint64_t el = read_current_el();
    int dtb_ok = dtb_is_valid(dtb_addr);

#ifdef PLATFORM_PHOENIX
    show_sign_of_life(el, dtb_ok);
#else
    uart_init();
    uart_puts("[FG#12] Phoenix Bare-Metal AArch64 Kernel Booted!\n");
    uart_puts("platform:  " PLAT_NAME "\n");
    uart_puts("CurrentEL: ");
    uart_put_hex(el);
    uart_putc('\n');
    uart_puts("dtb_addr:  ");
    uart_put_hex(dtb_addr);
    uart_putc('\n');
    uart_puts("dtb magic: ");
    uart_puts(dtb_ok ? "OK\n" : "MISSING/BAD\n");
#endif

    for (;;) {
        __asm__ volatile("wfe");
    }
}
