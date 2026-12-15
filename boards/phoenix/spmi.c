#include "spmi.h"
#include "hal/arch.h"
#include "hal/mmio.h"

/* PMIC Arbiter v5 registers */
#define PMIC_ARB_APID_MAP(n)    (SPMI_CORE_BASE + 0x0900UL + 4UL * (n))
#define PMIC_ARB_MAX_APIDS      512U
#define PMIC_ARB_OWNERSHIP(n)   (SPMI_CORE_BASE + 0x0700UL + 4UL * (n))   /* low 3 bits: owner EE */

/* Execution Environment 0 (APPS) */
#define PMIC_ARB_EE             0UL
#define PMIC_ARB_CHNLS_OFF(apid)  (SPMI_CHNLS_BASE  + 0x10000UL * (apid) + 0x1000UL * PMIC_ARB_EE)
#define PMIC_ARB_OBSRVR_OFF(apid) (SPMI_OBSRVR_BASE + 0x10000UL * PMIC_ARB_EE + 0x80UL * (apid))

#define PMIC_ARB_CMD            0x00UL
#define PMIC_ARB_CONFIG         0x04UL
#define PMIC_ARB_STATUS         0x08UL
#define PMIC_ARB_WDATA0         0x10UL
#define PMIC_ARB_RDATA0         0x18UL

#define PMIC_ARB_OP_EXT_WRITEL  0U
#define PMIC_ARB_OP_EXT_READL   1U

#define PMIC_ARB_STATUS_DONE    (1U << 0)
#define PMIC_ARB_STATUS_FAILURE (1U << 1)
#define PMIC_ARB_STATUS_DENIED  (1U << 2)
#define PMIC_ARB_STATUS_DROPPED (1U << 3)

static int spmi_find_apid(uint8_t sid, uint16_t addr)
{
    uint32_t target_ppid = (((uint32_t)sid & 0xFU) << 8) | (((uint32_t)addr >> 8) & 0xFFU);

    for (uint32_t apid = 0; apid < PMIC_ARB_MAX_APIDS; apid++) {
        uint32_t map = mmio_read32(PMIC_ARB_APID_MAP(apid));
        uint32_t ppid = (map >> 8) & 0xFFFU;
        if (ppid == target_ppid) {
            return (int)apid;
        }
    }
    return -1;
}

static int spmi_wait_done(uintptr_t base)
{
    for (uint32_t i = 0; i < 100000U; i++) {
        uint32_t st = mmio_read32(base + PMIC_ARB_STATUS);
        if (st & PMIC_ARB_STATUS_DONE) {
            if (st & (PMIC_ARB_STATUS_FAILURE | PMIC_ARB_STATUS_DENIED | PMIC_ARB_STATUS_DROPPED)) {
                return -1;
            }
            return 0;
        }
        arch_cpu_relax();
    }
    return -1;
}

int spmi_probe(uint8_t sid, uint16_t addr)
{
    return (spmi_find_apid(sid, addr) >= 0) ? 0 : -1;
}

int spmi_owner_ee(uint8_t sid, uint16_t addr)
{
    int apid = spmi_find_apid(sid, addr);

    if (apid < 0) {
        return -1;
    }
    return (int)(mmio_read32(PMIC_ARB_OWNERSHIP((uint32_t)apid)) & 0x7U);
}

int spmi_read(uint8_t sid, uint16_t addr, uint8_t *val)
{
    int apid = spmi_find_apid(sid, addr);
    if (apid < 0 || !val) {
        return -1;
    }

    uintptr_t base = PMIC_ARB_OBSRVR_OFF((uint32_t)apid);
    uint32_t cmd = (PMIC_ARB_OP_EXT_READL << 27) |
                   (((uint32_t)addr & 0xFFU) << 4) |
                   0U; /* bc = 0 -> 1 byte */

    mmio_write32(base + PMIC_ARB_CMD, cmd);
    if (spmi_wait_done(base) != 0) {
        return -1;
    }

    *val = (uint8_t)(mmio_read32(base + PMIC_ARB_RDATA0) & 0xFFU);
    return 0;
}

int spmi_write(uint8_t sid, uint16_t addr, uint8_t val)
{
    int apid = spmi_find_apid(sid, addr);
    if (apid < 0) {
        return -1;
    }

    uintptr_t base = PMIC_ARB_CHNLS_OFF((uint32_t)apid);
    uint32_t cmd = (PMIC_ARB_OP_EXT_WRITEL << 27) |
                   (((uint32_t)addr & 0xFFU) << 4) |
                   0U; /* bc = 0 -> 1 byte */

    mmio_write32(base + PMIC_ARB_WDATA0, (uint32_t)val);
    mmio_write32(base + PMIC_ARB_CMD, cmd);
    return spmi_wait_done(base);
}
