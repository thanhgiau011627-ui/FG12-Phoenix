#ifndef FG12_HAL_MMIO_H
#define FG12_HAL_MMIO_H

/* Plain volatile MMIO accessors for board and SoC drivers (not for kernel/). */

#include "types.h"

static inline uint32_t mmio_read32(uintptr_t addr)
{
    return *(volatile uint32_t *)addr;
}

static inline void mmio_write32(uintptr_t addr, uint32_t val)
{
    *(volatile uint32_t *)addr = val;
}

#endif /* FG12_HAL_MMIO_H */
