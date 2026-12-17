#ifndef FG12_KERNEL_MEMMAP_H
#define FG12_KERNEL_MEMMAP_H

#include "kernel/fdt.h"

/* Print the memory map over the kernel console. */
void memmap_dump(const struct memmap *mm);

#endif /* FG12_KERNEL_MEMMAP_H */
