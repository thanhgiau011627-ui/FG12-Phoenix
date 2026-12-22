#ifndef FG12_PHOENIX_PMIC_H
#define FG12_PHOENIX_PMIC_H

#include "types.h"

/* PMIC Slave IDs on SM7150 */
#define PMIC_SID_PM6150_0   0x00
#define PMIC_SID_PM6150_1   0x01
#define PMIC_SID_PM6150L_4  0x04
#define PMIC_SID_PM6150L_5  0x05

/* Common register offsets within a peripheral (periph base is 0xXX00) */
#define PMIC_PERIPH_TYPE        0x04
#define PMIC_PERIPH_SUBTYPE     0x05

/* Flash LED on PM6150L (SID 5, Base 0xd300) */
#define PMIC_FLASH_BASE         0xd300
#define FLASH_ENABLE_CONTROL    0x46
#define FLASH_STROBE_VOTE_MASK  0x47
#define FLASH_CURRENT_LED1      0x40
#define FLASH_CURRENT_LED2      0x41
#define FLASH_CURRENT_TORCH     0x43
#define FLASH_TORCH_EN          0x46

/* Vibrator LDO on PM6150 (SID 1, Base 0x5300) */
#define PMIC_VIB_BASE           0x5300
#define VIB_STATUS1             0x08
#define VIB_VMIN_CTL            0x40
#define VIB_VMAX_CTL            0x41
#define VIB_ENABLE              0x46

/* Power-on (PON) peripheral on PM6150 (SID 0, Base 0x0800). SOFT_RB_SPARE holds
 * the "reboot reason" the bootloader reads after a warm reset (same register and
 * encoding the Linux qcom-pon reboot-mode driver uses). VERIFY on hardware. */
#define PMIC_PON_BASE           0x0800
#define PON_INT_RT_STS          0x10    /* bit 0 = KPDPWR_N_SET, bit 1 = RESIN_N_SET */
#define PON_RT_KPDPWR_N         (1U << 0)
#define PON_SOFT_RB_SPARE       0x8F
#ifndef PON_REASON_SHIFT
#define PON_REASON_SHIFT        1       /* pm8998-style PON; try 2 for pm8916-style */
#endif
#ifndef PON_REASON_BOOTLOADER
#define PON_REASON_BOOTLOADER   0x2     /* reboot-mode "bootloader" */
#endif

/* Returns 0 if the PM6150 REVID peripheral (SID 0, 0x0100) is reachable. */
int  pmic_init(void);
int  pmic_read_revid(uint8_t sid, uint8_t *rev);
void pmic_flash_torch(int enable);
void pmic_vibrator(int enable);

/* Read PON SOFT_RB_SPARE without modifying it. Returns 0, -1 if the register's
 * peripheral is not mapped by the arbiter, -2 if the read failed. */
int  pmic_pon_probe(void);

/* Owner EE (0 = APPS) of the PON and vibrator peripherals; -1 if unmapped. */
int  pmic_pon_owner(void);
int  pmic_vib_owner(void);
int  pmic_pon_read(uint8_t *val);
int  pmic_power_key_pressed(void);  /* read-only KPDPWR_N status; 1 if pressed */
int  pmic_pon_write(uint8_t val);   /* raw write of SOFT_RB_SPARE; 0 on success */

/* Value that selects "bootloader" given the current register contents. */
uint8_t pmic_pon_bootloader_value(uint8_t current);

/*
 * Ask the bootloader to stop in fastboot on the next reset. Returns:
 *    0  written and read back correctly
 *   -1  reading SOFT_RB_SPARE failed (arbiter denied / PON not mapped)
 *   -2  writing SOFT_RB_SPARE failed
 *   -3  written, but the read-back value differs
 * *readback (if non-NULL) receives the last value read, or 0.
 */
int  pmic_request_bootloader(uint8_t *readback);

#endif /* FG12_PHOENIX_PMIC_H */
