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

/* Returns 0 if the PM6150 REVID peripheral (SID 0, 0x0100) is reachable. */
int  pmic_init(void);
int  pmic_read_revid(uint8_t sid, uint8_t *rev);
void pmic_flash_torch(int enable);
void pmic_vibrator(int enable);

#endif /* FG12_PHOENIX_PMIC_H */
