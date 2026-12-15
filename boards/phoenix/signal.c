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
 * After PHOENIX_FASTBOOT_AFTER_MS (default 30 s, 0 = never) the board asks the
 * bootloader to stop in fastboot and resets, so the device is recoverable
 * without button combinations.
 * If the PMIC arbiter cannot be found, nothing can be signalled; the device
 * powers off after 10 s instead (power-off == "kernel alive, SPMI broken").
 */

#ifndef PHOENIX_FASTBOOT_AFTER_MS
#define PHOENIX_FASTBOOT_AFTER_MS 30000U
#endif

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

/*
 * Reset into the bootloader (fastboot) and say how the reboot-reason write went
 * first, since there is no other way to find out:
 *   N long pulses: 1 = read failed, 2 = write failed, 3 = read-back differs,
 *                  4 = written and verified
 *   then the read-back byte, MSB first: short pulse = 0, long pulse = 1
 * Falls back to a plain reset. Never returns.
 */
static _Noreturn void reboot_to_fastboot(void)
{
    uint8_t rb = 0;
    int rc = pmic_request_bootloader(&rb);
    int longs = (rc == 0) ? 4 : (rc == -1) ? 1 : (rc == -2) ? 2 : 3;

    arch_delay_ms(1500U);
    for (int i = 0; i < longs; i++) {
        vib_pulse(600U);
        arch_delay_ms(500U);
    }
    arch_delay_ms(1500U);
    for (int bit = 7; bit >= 0; bit--) {
        vib_pulse(((rb >> bit) & 1U) ? 600U : 120U);
        arch_delay_ms(500U);
    }
    arch_delay_ms(1500U);

    arch_reboot();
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

    const uint64_t start = arch_timer_count();
    const uint64_t limit = (uint64_t)PHOENIX_FASTBOOT_AFTER_MS * arch_timer_freq() / 1000ULL;

    for (;;) {
        if (PHOENIX_FASTBOOT_AFTER_MS != 0U &&
            (arch_timer_count() - start) >= limit) {
            reboot_to_fastboot();
        }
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

/* Fault signal: 3 bursts of 5 fast torch flashes, then reset into fastboot. */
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

    reboot_to_fastboot();
}
