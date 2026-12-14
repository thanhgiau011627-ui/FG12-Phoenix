#ifndef FG12_SPMI_H
#define FG12_SPMI_H

#include "types.h"

/*
 * SPMI PMIC Arbiter v5 (Qualcomm SM7150)
 * Memory-mapped regions (from phoenix.dts):
 *   core:   0x0c440000
 *   chnls:  0x0c600000
 *   obsrvr: 0x0e600000
 *   cnfg:   0x0c40a000
 */

#define SPMI_CORE_BASE    0x0c440000UL
#define SPMI_CHNLS_BASE   0x0c600000UL
#define SPMI_OBSRVR_BASE  0x0e600000UL
#define SPMI_CNFG_BASE    0x0c40a000UL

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

int spmi_init(void);
int spmi_read(uint8_t sid, uint16_t addr, uint8_t *val);
int spmi_write(uint8_t sid, uint16_t addr, uint8_t val);

/* High-level status & signaling functions */
int pmic_read_revid(uint8_t sid, uint8_t *rev);
void pmic_flash_torch(int enable);
void pmic_vibrator(int enable);

#endif /* FG12_SPMI_H */
