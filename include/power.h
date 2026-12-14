#ifndef FG12_POWER_H
#define FG12_POWER_H

#include "types.h"

/* Standard PSCI function IDs */
#define PSCI_0_2_FN_SYSTEM_RESET    0x84000009U
#define PSCI_0_2_FN_SYSTEM_OFF      0x84000008U

void psci_system_reset(void);
void psci_system_off(void);

#endif /* FG12_POWER_H */
