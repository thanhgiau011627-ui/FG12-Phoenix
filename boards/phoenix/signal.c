#include "hal/arch.h"
#include "hal/board.h"
#include "hal/mmio.h"
#include "fb.h"
#include "pmic.h"
#include "platform.h"
#include "usb_dwc3.h"

#ifndef PHOENIX_USB_CONSOLE
#define PHOENIX_USB_CONSOLE 0
#endif

/*
 * Out-of-band boot reporting for a device with no console.
 *
 * Vibration pattern, repeated every ~3 s once the kernel is running:
 *   1 short pulse                  kernel_main() was reached, PMIC reachable
 *   + 1 long pulse                 DTB header validated
 *   + 2 short pulses               PM6150 REVID read succeeded
 * PHOENIX_FASTBOOT_AFTER_MS (default 0 = disabled) would run the experiments
 * below at that time. Getting back to fastboot automatically does not work yet
 * (see docs/ARCHITECTURE.md, "Known gaps"); use Vol- + Power.
 * If the PMIC arbiter cannot be found, nothing can be signalled; the device
 * powers off after 10 s instead (power-off == "kernel alive, SPMI broken").
 */

/* 0 (default): at the timeout only READ the PON reboot-reason register and
 * report what happened, then keep running. 1: also write the "bootloader"
 * reason and reset. Start with 0 until the read path is known to be safe. */
#ifndef PHOENIX_PON_WRITE
#define PHOENIX_PON_WRITE 0
#endif

/* 1: after the read-only probe, run the staged PON write experiment
 * (see pon_write_experiment). 0: probe only. */
#ifndef PHOENIX_PON_EXPERIMENT
#define PHOENIX_PON_EXPERIMENT 0   /* writing PON powers the device off: keep off */
#endif

/* 1: run the read-only PON probe (3/4/5 ticks) at the timeout. */
#ifndef PHOENIX_PON_DIAG
#define PHOENIX_PON_DIAG 0
#endif

/* 1: at the timeout, write the bootloader reason to IMEM and reset. */
#ifndef PHOENIX_IMEM_EXPERIMENT
#define PHOENIX_IMEM_EXPERIMENT 0   /* IMEM write works but ABL ignores it */
#endif

#ifndef PHOENIX_FASTBOOT_AFTER_MS
#define PHOENIX_FASTBOOT_AFTER_MS 0U   /* 0 = never: no automatic way back to fastboot works yet */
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

static void delay_ms_poll(uint32_t ms)
{
#if PHOENIX_USB_CONSOLE
    uint64_t start = arch_timer_count();
    uint64_t ticks = (uint64_t)ms * arch_timer_freq() / 1000ULL;
    while ((arch_timer_count() - start) < ticks) {
        usb_dwc3_poll();
        arch_cpu_relax();
    }
#else
    arch_delay_ms(ms);
#endif
}

static void vib_pulse(uint32_t ms)
{
    pmic_vibrator(1);
    delay_ms_poll(ms);
    pmic_vibrator(0);
}

/* n very short pulses: a progress marker (the last one heard before the device
 * dies tells which step killed it). */
static void ticks(int n)
{
    arch_delay_ms(1200U);
    for (int i = 0; i < n; i++) {
        vib_pulse(60U);
        arch_delay_ms(180U);
    }
    arch_delay_ms(800U);
}

static void long_pulses(int n)
{
    arch_delay_ms(1200U);
    for (int i = 0; i < n; i++) {
        vib_pulse(600U);
        arch_delay_ms(500U);
    }
    arch_delay_ms(800U);
}

static void byte_pulses(uint8_t v)
{
    arch_delay_ms(1200U);
    for (int bit = 7; bit >= 0; bit--) {
        vib_pulse(((v >> bit) & 1U) ? 600U : 120U);
        arch_delay_ms(500U);
    }
    arch_delay_ms(800U);
}

/*
 * Staged write experiment, one step per tick marker. The LAST tick count heard
 * before the device dies identifies the step that killed it:
 *   6 ticks -> about to write the SAME value back (state-neutral)
 *   2 long  -> that write returned an error (denied)   [stop]
 *   7 ticks -> survived; about to write the "bootloader" value
 *   2 long  -> write returned an error                 [stop]
 *   8 ticks -> survived; then the read-back byte (MSB first)
 *   9 ticks -> about to reset (does the bootloader honour the reason?)
 */
static void pon_write_experiment(uint8_t original)
{
    uint8_t rb = 0;

    ticks(6);
    if (pmic_pon_write(original) != 0) {
        long_pulses(2);
        return;
    }

    ticks(7);
    if (pmic_pon_write(pmic_pon_bootloader_value(original)) != 0) {
        long_pulses(2);
        return;
    }

    ticks(8);
    (void)pmic_pon_read(&rb);
    byte_pulses(rb);

    ticks(9);
    arch_reboot();
}

/*
 * IMEM restart_reason experiment (plain memory write, no SPMI). Reported by
 * tick markers; the last tick heard before the device dies names the step:
 *   6 ticks -> about to READ the IMEM word
 *   7 ticks -> read survived; then the word's low byte (MSB first, long = 1)
 *   (write RESTART_REASON_BOOTLOADER, read back)
 *   8 ticks -> write survived; then 4 long pulses = read-back equals what was
 *              written, 3 long pulses = it differs (IMEM not writable/aliased)
 *   9 ticks -> about to reset: fastboot = reason honoured; off or a normal
 *              boot = the bootloader reads the reason somewhere else
 */
static void imem_experiment(void)
{
    ticks(6);
    uint32_t before = mmio_read32(PLAT_IMEM_RESTART_REASON);

    ticks(7);
    byte_pulses((uint8_t)before);

    mmio_write32(PLAT_IMEM_RESTART_REASON, RESTART_REASON_BOOTLOADER);
    arch_mb();
    uint32_t after = mmio_read32(PLAT_IMEM_RESTART_REASON);

    ticks(8);
    long_pulses(after == RESTART_REASON_BOOTLOADER ? 4 : 3);

    ticks(9);
    arch_reboot();
}

/*
 * Read-only probe of PON SOFT_RB_SPARE, reported by vibration:
 *   1 tick  -> about to look the register up in the arbiter
 *   1 long  -> not mapped (probe failed)       [stop]
 *   2 ticks -> mapped, about to read
 *   2 long  -> read failed (denied)            [stop]
 *   3 ticks -> read OK, then the 8-bit value, MSB first (long=1, short=0)
 */
static void pon_diagnostics(void)
{
    uint8_t v = 0;

    ticks(1);
    if (pmic_pon_probe() != 0) {
        long_pulses(1);
        return;
    }
    ticks(2);
    if (pmic_pon_read(&v) != 0) {
        long_pulses(2);
        return;
    }
    ticks(3);
    byte_pulses(v);

    /* Ownership (who may WRITE): 4 ticks + PON owner byte, 5 ticks + vibrator
     * owner byte. A byte of 0 means APPS owns it; 0xFF means not mapped. */
    int pon_owner = pmic_pon_owner();
    int vib_owner = pmic_vib_owner();

    ticks(4);
    byte_pulses((uint8_t)pon_owner);
    ticks(5);
    byte_pulses((uint8_t)vib_owner);

    if (PHOENIX_PON_EXPERIMENT) {
        pon_write_experiment(v);
    }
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

    int diag_done = 0;
    int usb_cfg_buzz_done = 0;
    uint32_t pwr_hold_ms = 0U;

    /* One-shot boot heartbeat (no endless buzzing). */
    delay_ms_poll(400U);
    vib_pulse(100U);                          /* kernel alive */
    delay_ms_poll(400U);
    if (report->dtb_ok) {                     /* 1 long = DTB valid */
        vib_pulse(450U);
        delay_ms_poll(400U);
    }
    if (revid_ok) {                           /* 2 short = REVID read OK */
        vib_pulse(100U);
        delay_ms_poll(200U);
        vib_pulse(100U);
    }
#if PHOENIX_USB_CONSOLE
    if (usb_dwc3_init_status() < USB_DWC3_ST_READY) {
        /* 1 extra very long buzz (1s) = USB init returned error (GDSC/ID/RST). */
        delay_ms_poll(700U);
        vib_pulse(1000U);
    }
#endif

    for (;;) {
        if (PHOENIX_FASTBOOT_AFTER_MS != 0U && !diag_done &&
            (arch_timer_count() - start) >= limit) {
            if (PHOENIX_PON_WRITE) {
                reboot_to_fastboot();
            }
            if (PHOENIX_PON_DIAG) {
                pon_diagnostics();
            }
            if (PHOENIX_IMEM_EXPERIMENT) {
                imem_experiment();
            }
            diag_done = 1;
        }

#if PHOENIX_USB_CONSOLE
        /* Announce USB configured ONCE when host finishes enumeration. */
        if (!usb_cfg_buzz_done && usb_dwc3_is_configured()) {
            usb_cfg_buzz_done = 1;
            vib_pulse(120U);
            delay_ms_poll(150U);
            vib_pulse(120U);
        }
#endif

        /* Poll Power button (read-only KPDPWR_N): hold ~1.5 s to power off. */
        if (pmic_power_key_pressed()) {
            pwr_hold_ms += 20U;
            if (pwr_hold_ms >= 1500U) {
                vib_pulse(120U);
                arch_delay_ms(200U);
                arch_poweroff();
            }
        } else {
            pwr_hold_ms = 0U;
        }

        delay_ms_poll(20U);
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

    if (PHOENIX_PON_WRITE) {
        reboot_to_fastboot();
    }
    arch_reboot();
}
