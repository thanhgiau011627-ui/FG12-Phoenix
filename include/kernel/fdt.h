#ifndef FG12_KERNEL_FDT_H
#define FG12_KERNEL_FDT_H

#include "types.h"

/*
 * Flattened device tree reader, limited to what early boot needs: the RAM
 * banks (/memory) and everything that must not be handed out as free memory
 * (/memreserve/ entries and /reserved-memory children that carry a `reg`).
 *
 * The parser treats the blob as hostile: every offset and length is checked
 * against the header's totalsize, and it only ever reads single bytes, so it
 * is safe to call before the MMU is on.
 */

#define FDT_MAX_SIZE            (16UL * 1024UL * 1024UL)   /* sanity limit */

#define MEMMAP_MAX_RAM          8U
#define MEMMAP_MAX_RESERVED     64U

#define MEM_RES_NOMAP           (1U << 0)   /* "no-map": never map it */
#define MEM_RES_REUSABLE        (1U << 1)   /* "reusable" */
#define MEM_RES_MEMRESERVE      (1U << 2)   /* from the /memreserve/ block */

struct mem_range {
    uint64_t    base;
    uint64_t    size;
    uint32_t    flags;
    const char *name;   /* node name inside the blob; "memreserve" for the map */
};

struct memmap {
    struct mem_range ram[MEMMAP_MAX_RAM];
    unsigned         nram;
    struct mem_range reserved[MEMMAP_MAX_RESERVED];
    unsigned         nreserved;
    int              truncated;   /* non-zero if some ranges did not fit */
};

#define FDT_OK              0
#define FDT_ERR_NULL        (-1)
#define FDT_ERR_MAGIC       (-2)
#define FDT_ERR_SIZE        (-3)   /* totalsize/offsets out of range */
#define FDT_ERR_VERSION     (-4)
#define FDT_ERR_STRUCT      (-5)   /* malformed structure block */
#define FDT_ERR_CELLS       (-6)   /* #address-cells/#size-cells not 1 or 2 */
#define FDT_ERR_NO_MEMORY   (-7)   /* no usable /memory range */

/*
 * Fill *mm from the blob. On FDT_ERR_NO_MEMORY the reserved list is still
 * valid; on any other error *mm holds whatever was parsed before the error.
 */
int fdt_get_memmap(const void *fdt, struct memmap *mm);

const char *fdt_strerror(int err);

#endif /* FG12_KERNEL_FDT_H */
