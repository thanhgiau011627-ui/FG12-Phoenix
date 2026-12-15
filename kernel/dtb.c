#include "kernel/dtb.h"
#include "hal/board.h"

int dtb_is_valid(uint64_t dtb_addr)
{
    /* Reject the pointer before touching it: a bad read with no usable
     * exception path would hang or reset the device. */
    if (dtb_addr < (uint64_t)board_ram_base() || (dtb_addr & 7U) != 0U) {
        return 0;
    }

    uint32_t raw = *(volatile uint32_t *)(uintptr_t)dtb_addr;
    uint32_t magic = __builtin_bswap32(raw);   /* FDT is big-endian */

    return magic == FDT_MAGIC;
}
