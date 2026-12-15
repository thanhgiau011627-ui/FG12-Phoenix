#ifndef FG12_PHOENIX_SPMI_H
#define FG12_PHOENIX_SPMI_H

#include "types.h"

/*
 * SPMI PMIC Arbiter v5 (Qualcomm SM7150). This is an SoC IP block, kept in
 * its own file pair so it can move to soc/sm7150/ unchanged.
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

/* Returns 0 if the arbiter maps a peripheral at (sid, addr). */
int spmi_probe(uint8_t sid, uint16_t addr);

/* Execution Environment that owns (may write) the peripheral at (sid, addr):
 * 0 = APPS. Returns -1 if the peripheral is not mapped. Read-only. */
int spmi_owner_ee(uint8_t sid, uint16_t addr);
int spmi_read(uint8_t sid, uint16_t addr, uint8_t *val);
int spmi_write(uint8_t sid, uint16_t addr, uint8_t val);

#endif /* FG12_PHOENIX_SPMI_H */
