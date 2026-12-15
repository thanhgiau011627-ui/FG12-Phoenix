#include "hal/arch.h"
#include "hal/board.h"
#include "fb.h"
#include "pmic.h"
#include "platform.h"

/*
 * Out-of-band boot reporting for a device with no console.
 *
 * Vibration pattern, repeated every ~3 s once the kernel is running:
 *   1 short pulse                  kernel_main() was reached, PMIC reachable
 *   + 1 long pulse                 DTB header validated
 *   + 2 short pulses               PM6150 REVID read succeeded
 * If the PMIC arbiter cannot be found, nothing can be signalled; the device
 * powers off after 10 s instead (power-off == "kernel alive, SPMI broken").
 */

/* Painting the splash buffer is off by default: the device is normally run
 * with the panel removed, and the address is still unverified. */
#ifndef PHOENIX_FB_SIGNAL
#define PHOENIX_FB_SIGNAL 0
#endif

/*
 *   row 0 : green bar        -> kernel_main() was reached
 *   row 1 : N white squares  -> privilege level = N (expect 1)
 *   row 2 : square           -> green = DTB magic OK, magenta = bad/missing
 */
static void show_sign_of_life(unsigned el, int dtb_ok)
{
    const uint32_t sq = 96U, gap = 32U, x0 = 48U;

    fb_clear(FB_BLACK);
    fb_fill_rect(0, 0, PLAT_FB_WIDTH, 64, FB_GREEN);

    for (uint32_t i = 0; i < el; i++) {
        fb_fill_rect(x0 + i * (sq + gap), 160, sq, sq, FB_WHITE);
    }

    fb_fill_rect(x0, 320, sq, sq, dtb_ok ? FB_GREEN : FB_MAGENTA);
}

static void vib_pulse(uint32_t ms)
{
    pmic_vibrator(1);
    arch_delay_ms(ms);
    pmic_vibrator(0);
}

void board_signal_boot(const struct boot_report *report)
{
    uint8_t rev = 0;

    if (PHOENIX_FB_SIGNAL) {
        show_sign_of_life(report->privilege_level, report->dtb_ok);
    }

    int pmic_ok = (pmic_init() == 0);
    int revid_ok = pmic_ok &&
                   (pmic_read_revid(PMIC_SID_PM6150_0, &rev) == 0) && rev != 0U;

    if (!pmic_ok) {
        arch_delay_ms(10000U);
        arch_poweroff();
    }

    for (;;) {
        arch_delay_ms(3000U);
        vib_pulse(100U);                      /* always: kernel alive */
        arch_delay_ms(600U);
        if (report->dtb_ok) {                 /* 1 long pulse = DTB valid */
            vib_pulse(500U);
            arch_delay_ms(600U);
        }
        if (revid_ok) {                       /* 2 short pulses = REVID read OK */
            vib_pulse(100U);
            arch_delay_ms(200U);
            vib_pulse(100U);
        }
    }
}

/* Fault signal: 3 bursts of 5 fast torch flashes, then reset. */
void board_fault(void)
{
    for (int cycle = 0; cycle < 3; cycle++) {
        for (int i = 0; i < 5; i++) {
            pmic_flash_torch(1);
            arch_delay_ms(80U);
            pmic_flash_torch(0);
            arch_delay_ms(80U);
        }
        arch_delay_ms(1000U);
    }

    arch_reboot();
}
