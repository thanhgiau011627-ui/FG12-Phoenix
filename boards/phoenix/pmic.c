#include "pmic.h"
#include "spmi.h"

int pmic_init(void)
{
    return spmi_probe(PMIC_SID_PM6150_0, 0x0100U);
}

int pmic_read_revid(uint8_t sid, uint8_t *rev)
{
    return spmi_read(sid, 0x0104U, rev);
}

void pmic_vibrator(int enable)
{
    if (enable) {
        /* 3000 mV (0x0BB8) per phoenix.dts qcom,vib-ldo-volt-uv */
        (void)spmi_write(PMIC_SID_PM6150_1, PMIC_VIB_BASE + VIB_VMIN_CTL, 0xB8U);
        (void)spmi_write(PMIC_SID_PM6150_1, PMIC_VIB_BASE + VIB_VMAX_CTL, 0x0BU);
        (void)spmi_write(PMIC_SID_PM6150_1, PMIC_VIB_BASE + VIB_ENABLE, 0x80U);
    } else {
        (void)spmi_write(PMIC_SID_PM6150_1, PMIC_VIB_BASE + VIB_ENABLE, 0x00U);
    }
}

void pmic_flash_torch(int enable)
{
    if (enable) {
        /* Enable torch channel at modest current */
        (void)spmi_write(PMIC_SID_PM6150L_5, PMIC_FLASH_BASE + FLASH_CURRENT_TORCH, 0x10U);
        (void)spmi_write(PMIC_SID_PM6150L_5, PMIC_FLASH_BASE + FLASH_TORCH_EN, 0x80U);
        (void)spmi_write(PMIC_SID_PM6150L_5, PMIC_FLASH_BASE + FLASH_STROBE_VOTE_MASK, 0x08U);
    } else {
        (void)spmi_write(PMIC_SID_PM6150L_5, PMIC_FLASH_BASE + FLASH_STROBE_VOTE_MASK, 0x00U);
        (void)spmi_write(PMIC_SID_PM6150L_5, PMIC_FLASH_BASE + FLASH_TORCH_EN, 0x00U);
    }
}

int pmic_pon_owner(void)
{
    return spmi_owner_ee(PMIC_SID_PM6150_0, PMIC_PON_BASE + PON_SOFT_RB_SPARE);
}

int pmic_vib_owner(void)
{
    return spmi_owner_ee(PMIC_SID_PM6150_1, PMIC_VIB_BASE + VIB_ENABLE);
}

int pmic_pon_probe(void)
{
    return spmi_probe(PMIC_SID_PM6150_0, PMIC_PON_BASE + PON_SOFT_RB_SPARE);
}

int pmic_pon_read(uint8_t *val)
{
    return spmi_read(PMIC_SID_PM6150_0, PMIC_PON_BASE + PON_SOFT_RB_SPARE, val) == 0 ? 0 : -2;
}

int pmic_power_key_pressed(void)
{
    uint8_t sts = 0;
    if (spmi_read(PMIC_SID_PM6150_0, PMIC_PON_BASE + PON_INT_RT_STS, &sts) != 0) {
        return 0;
    }
    return (sts & PON_RT_KPDPWR_N) ? 1 : 0;
}

int pmic_pon_write(uint8_t val)
{
    return spmi_write(PMIC_SID_PM6150_0, PMIC_PON_BASE + PON_SOFT_RB_SPARE, val);
}

uint8_t pmic_pon_bootloader_value(uint8_t current)
{
    const uint8_t keep_mask = (uint8_t)((1U << PON_REASON_SHIFT) - 1U);

    return (uint8_t)((current & keep_mask) | (PON_REASON_BOOTLOADER << PON_REASON_SHIFT));
}

int pmic_request_bootloader(uint8_t *readback)
{
    const uint16_t reg = PMIC_PON_BASE + PON_SOFT_RB_SPARE;
    const uint8_t keep_mask = (uint8_t)((1U << PON_REASON_SHIFT) - 1U);
    uint8_t cur = 0;
    uint8_t want;
    uint8_t got = 0;

    if (readback) {
        *readback = 0;
    }
    if (spmi_read(PMIC_SID_PM6150_0, reg, &cur) != 0) {
        return -1;
    }

    want = (uint8_t)((cur & keep_mask) | (PON_REASON_BOOTLOADER << PON_REASON_SHIFT));
    if (spmi_write(PMIC_SID_PM6150_0, reg, want) != 0) {
        return -2;
    }
    if (spmi_read(PMIC_SID_PM6150_0, reg, &got) != 0) {
        return -1;
    }
    if (readback) {
        *readback = got;
    }
    return (got == want) ? 0 : -3;
}
