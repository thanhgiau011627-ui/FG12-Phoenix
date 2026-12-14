#include "types.h"
#include "platform.h"
#include "uart.h"
#include "fb.h"
#include "timer.h"
#include "exception.h"
#ifdef PLATFORM_PHOENIX
#include "spmi.h"
#include "power.h"
#endif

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

static void flash_blink(int count, uint32_t on_ms, uint32_t off_ms)
{
    for (int i = 0; i < count; i++) {
        pmic_flash_torch(1);
        timer_delay_ms(on_ms);
        pmic_flash_torch(0);
        if (i + 1 < count) {
            timer_delay_ms(off_ms);
        }
    }
}

static void vib_pulse(uint32_t ms)
{
    pmic_vibrator(1);
    timer_delay_ms(ms);
    pmic_vibrator(0);
}

static void headless_sign_of_life(int dtb_ok)
{
    uint8_t rev = 0;
    int spmi_ok = (spmi_init() == 0);
    int revid_ok = spmi_ok &&
                   (pmic_read_revid(PMIC_SID_PM6150_0, &rev) == 0) && rev != 0U;

    if (!spmi_ok) {
        /* Khong ra hieu bang PMIC duoc: tat nguon sau 10 s lam dau "kernel dang song" */
        timer_delay_ms(10000U);
        psci_system_off();
    }

        for (;;) { 
        timer_delay_ms(3000U);
        vib_pulse(100U);                      /* luon co: kernel song */
        timer_delay_ms(600U);
        if (dtb_ok) {                         /* 1 nhip DAI = DTB hop le */
            vib_pulse(500U);
            timer_delay_ms(600U);
        }
        if (revid_ok) {                       /* 2 nhip NGAN = doc REVID duoc */
            vib_pulse(100U);
            timer_delay_ms(200U);
            vib_pulse(100U);
        }
    }
}
#endif

void kernel_main(uint64_t dtb_addr)
{
    exception_init();

    uint64_t el = read_current_el();
    int dtb_ok = dtb_is_valid(dtb_addr);

#ifdef PLATFORM_PHOENIX
    // show_sign_of_life(el, dtb_ok);
    headless_sign_of_life(dtb_ok);
#else
    uart_init();
    uart_puts("[FG#12] Phoenix Bare-Metal AArch64 Kernel Booted!\n");
    uart_puts("platform:  " PLAT_NAME "\n");
    uart_puts("CurrentEL: ");
    uart_put_hex(el);
    uart_putc('\n');
    uart_puts("CNTFRQ:    ");
    uart_put_hex(timer_get_freq());
    uart_putc('\n');
    uart_puts("dtb_addr:  ");
    uart_put_hex(dtb_addr);
    uart_putc('\n');
    uart_puts("dtb magic: ");
    uart_puts(dtb_ok ? "OK\n" : "MISSING/BAD\n");
    timer_delay_ms(10U);
    uart_puts("timer 10ms: OK\n");
#endif

    for (;;) {
        __asm__ volatile("wfe");
    }
}
