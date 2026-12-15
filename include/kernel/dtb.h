#ifndef FG12_KERNEL_DTB_H
#define FG12_KERNEL_DTB_H

#include "types.h"

#define FDT_MAGIC 0xd00dfeedU   /* LAYER_OK: flattened-device-tree format constant */

/*
 * Returns non-zero if dtb_addr points into RAM, is 8-byte aligned and starts
 * with the FDT magic. A bad pointer must be rejected before it is read.
 */
int dtb_is_valid(uint64_t dtb_addr);

#endif /* FG12_KERNEL_DTB_H */
