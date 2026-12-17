#include "kernel/fdt.h"
#include "kernel/dtb.h"
#include "kernel/kstring.h"

#define FDT_BEGIN_NODE      0x1U
#define FDT_END_NODE        0x2U
#define FDT_PROP            0x3U
#define FDT_NOP             0x4U
#define FDT_END             0x9U

#define FDT_HEADER_SIZE     40U
#define FDT_MIN_VERSION     16U
#define FDT_MAX_COMPAT      17U
#define FDT_MAX_DEPTH       24U

/* Per the DT specification, these apply when a node does not say otherwise. */
#define DEFAULT_ADDR_CELLS  2U
#define DEFAULT_SIZE_CELLS  1U

struct fdt_hdr {
    uint32_t totalsize;
    uint32_t off_struct;
    uint32_t struct_end;     /* off_struct + size_dt_struct (or totalsize if v16) */
    uint32_t off_strings;
    uint32_t size_strings;
    uint32_t off_rsvmap;
};

struct cells {
    uint32_t addr;
    uint32_t size;
};

/* What is known about the node currently being read. Properties always come
 * before sub-nodes in the structure block, so a node is complete at its first
 * BEGIN_NODE (a child) or at its END_NODE. */
struct node {
    const char    *name;
    struct cells   child;      /* #address-cells/#size-cells for the children */
    const uint8_t *reg;
    uint32_t       reg_len;
    uint32_t       flags;
    int            is_memory;
    int            done;
};

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |  (uint32_t)p[3];
}

static uint64_t be64(const uint8_t *p)
{
    return ((uint64_t)be32(p) << 32) | (uint64_t)be32(p + 4);
}

static uint32_t align4(uint32_t v)
{
    return (v + 3U) & ~3U;
}

const char *fdt_strerror(int err)
{
    switch (err) {
    case FDT_OK:             return "ok";
    case FDT_ERR_NULL:       return "null pointer";
    case FDT_ERR_MAGIC:      return "bad magic";
    case FDT_ERR_SIZE:       return "bad size or offsets";
    case FDT_ERR_VERSION:    return "unsupported version";
    case FDT_ERR_STRUCT:     return "malformed structure block";
    case FDT_ERR_CELLS:      return "unsupported #address-cells/#size-cells";
    case FDT_ERR_NO_MEMORY:  return "no /memory range";
    default:                 return "unknown error";
    }
}

static int read_header(const uint8_t *fdt, struct fdt_hdr *h)
{
    if (be32(fdt) != FDT_MAGIC) {
        return FDT_ERR_MAGIC;
    }

    uint32_t totalsize = be32(fdt + 4);
    uint32_t version = be32(fdt + 20);
    uint32_t last_comp = be32(fdt + 24);

    if (version < FDT_MIN_VERSION || last_comp > FDT_MAX_COMPAT) {
        return FDT_ERR_VERSION;
    }
    if (totalsize < FDT_HEADER_SIZE || totalsize > FDT_MAX_SIZE) {
        return FDT_ERR_SIZE;
    }

    h->totalsize = totalsize;
    h->off_rsvmap = be32(fdt + 16);
    h->off_struct = be32(fdt + 8);
    h->off_strings = be32(fdt + 12);
    h->size_strings = be32(fdt + 32);

    uint64_t struct_end = (version >= 17U)
        ? (uint64_t)h->off_struct + be32(fdt + 36)
        : (uint64_t)totalsize;

    if ((h->off_rsvmap & 7U) != 0U || h->off_rsvmap < FDT_HEADER_SIZE ||
        (uint64_t)h->off_rsvmap + 16U > totalsize) {
        return FDT_ERR_SIZE;
    }
    if ((h->off_struct & 3U) != 0U || h->off_struct < FDT_HEADER_SIZE ||
        struct_end > totalsize || struct_end < (uint64_t)h->off_struct + 4U) {
        return FDT_ERR_SIZE;
    }
    if ((uint64_t)h->off_strings + h->size_strings > totalsize) {
        return FDT_ERR_SIZE;
    }

    h->struct_end = (uint32_t)struct_end;
    return FDT_OK;
}

static void add_range(struct mem_range *arr, unsigned cap, unsigned *count,
                      int *truncated, uint64_t base, uint64_t size,
                      uint32_t flags, const char *name)
{
    if (*count >= cap) {
        *truncated = 1;
        return;
    }
    arr[*count].base = base;
    arr[*count].size = size;
    arr[*count].flags = flags;
    arr[*count].name = name;
    (*count)++;
}

static int read_memreserve(const uint8_t *fdt, const struct fdt_hdr *h,
                           struct memmap *mm)
{
    for (uint64_t off = h->off_rsvmap; off + 16U <= h->totalsize; off += 16U) {
        uint64_t base = be64(fdt + off);
        uint64_t size = be64(fdt + off + 8U);

        if (base == 0U && size == 0U) {
            return FDT_OK;
        }
        if (size == 0U) {
            continue;
        }
        if (size > UINT64_MAX - base) {
            return FDT_ERR_STRUCT;
        }
        add_range(mm->reserved, MEMMAP_MAX_RESERVED, &mm->nreserved,
                  &mm->truncated, base, size, MEM_RES_MEMRESERVE, "memreserve");
    }
    return FDT_ERR_STRUCT;   /* terminator missing */
}

static uint64_t read_cells(const uint8_t *p, uint32_t cells)
{
    return (cells == 2U) ? be64(p) : (uint64_t)be32(p);
}

/* Turn a node's `reg` into ranges, using the cell sizes of its parent. */
static int collect(struct memmap *mm, int is_ram, const struct node *n,
                   struct cells c)
{
    if (n->reg == NULL) {
        return FDT_OK;   /* dynamically placed region: nothing fixed to record */
    }
    if ((c.addr != 1U && c.addr != 2U) || (c.size != 1U && c.size != 2U)) {
        return FDT_ERR_CELLS;
    }

    uint32_t entry = (c.addr + c.size) * 4U;

    if (n->reg_len % entry != 0U) {
        return FDT_ERR_STRUCT;
    }

    for (uint32_t off = 0; off < n->reg_len; off += entry) {
        uint64_t base = read_cells(n->reg + off, c.addr);
        uint64_t size = read_cells(n->reg + off + c.addr * 4U, c.size);

        if (size == 0U) {
            continue;
        }
        if (size > UINT64_MAX - base) {
            return FDT_ERR_STRUCT;
        }
        if (is_ram) {
            add_range(mm->ram, MEMMAP_MAX_RAM, &mm->nram, &mm->truncated,
                      base, size, 0U, n->name);
        } else {
            add_range(mm->reserved, MEMMAP_MAX_RESERVED, &mm->nreserved,
                      &mm->truncated, base, size, n->flags, n->name);
        }
    }
    return FDT_OK;
}

static int finish(struct node *st, int depth, struct memmap *mm)
{
    struct node *n = &st[depth];

    if (n->done) {
        return FDT_OK;
    }
    n->done = 1;

    if (depth == 1 && n->is_memory) {
        return collect(mm, 1, n, st[0].child);
    }
    if (depth == 2 && kstrcmp(st[1].name, "reserved-memory") == 0) {
        return collect(mm, 0, n, st[1].child);
    }
    return FDT_OK;
}

static void node_init(struct node *n, const char *name)
{
    n->name = name;
    n->child.addr = DEFAULT_ADDR_CELLS;
    n->child.size = DEFAULT_SIZE_CELLS;
    n->reg = NULL;
    n->reg_len = 0;
    n->flags = 0;
    n->is_memory = 0;
    n->done = 0;
}

/* Name of the property whose name string starts at strings+nameoff, or NULL if
 * it is outside the strings block or not terminated inside it. */
static const char *prop_name(const uint8_t *fdt, const struct fdt_hdr *h,
                             uint32_t nameoff)
{
    if (nameoff >= h->size_strings) {
        return NULL;
    }
    for (uint32_t i = nameoff; i < h->size_strings; i++) {
        if (fdt[h->off_strings + i] == 0U) {
            return (const char *)fdt + h->off_strings + nameoff;
        }
    }
    return NULL;
}

static void apply_prop(struct node *n, const char *name, const uint8_t *data,
                       uint32_t len)
{
    if (kstrcmp(name, "reg") == 0) {
        n->reg = data;
        n->reg_len = len;
    } else if (kstrcmp(name, "#address-cells") == 0 && len == 4U) {
        n->child.addr = be32(data);
    } else if (kstrcmp(name, "#size-cells") == 0 && len == 4U) {
        n->child.size = be32(data);
    } else if (kstrcmp(name, "device_type") == 0) {
        n->is_memory = (len == 7U && kmemcmp(data, "memory", 7U) == 0);
    } else if (kstrcmp(name, "no-map") == 0) {
        n->flags |= MEM_RES_NOMAP;
    } else if (kstrcmp(name, "reusable") == 0) {
        n->flags |= MEM_RES_REUSABLE;
    }
}

int fdt_get_memmap(const void *blob, struct memmap *mm)
{
    if (blob == NULL || mm == NULL) {
        return FDT_ERR_NULL;
    }

    const uint8_t *fdt = blob;
    struct fdt_hdr h;
    struct node st[FDT_MAX_DEPTH];
    int depth = -1;
    int seen_root = 0;
    int rc;

    mm->nram = 0;
    mm->nreserved = 0;
    mm->truncated = 0;

    rc = read_header(fdt, &h);
    if (rc != FDT_OK) {
        return rc;
    }
    rc = read_memreserve(fdt, &h, mm);
    if (rc != FDT_OK) {
        return rc;
    }

    uint32_t off = h.off_struct;
    const uint32_t end = h.struct_end;

    for (;;) {
        if (end - off < 4U) {
            return FDT_ERR_STRUCT;
        }
        uint32_t token = be32(fdt + off);
        off += 4U;

        if (token == FDT_NOP) {
            continue;
        }

        if (token == FDT_BEGIN_NODE) {
            if (depth < 0 && seen_root) {
                return FDT_ERR_STRUCT;
            }
            if (depth >= 0) {
                rc = finish(st, depth, mm);
                if (rc != FDT_OK) {
                    return rc;
                }
            }
            if (depth + 1 >= (int)FDT_MAX_DEPTH) {
                return FDT_ERR_STRUCT;
            }

            uint32_t n = 0;

            while (off + n < end && fdt[off + n] != 0U) {
                n++;
            }
            if (off + n >= end) {
                return FDT_ERR_STRUCT;
            }
            const char *name = (const char *)fdt + off;

            off = align4(off + n + 1U);
            if (off > end) {
                return FDT_ERR_STRUCT;
            }

            depth++;
            seen_root = 1;
            node_init(&st[depth], name);
            continue;
        }

        if (token == FDT_END_NODE) {
            if (depth < 0) {
                return FDT_ERR_STRUCT;
            }
            rc = finish(st, depth, mm);
            if (rc != FDT_OK) {
                return rc;
            }
            depth--;
            continue;
        }

        if (token == FDT_PROP) {
            if (depth < 0 || end - off < 8U) {
                return FDT_ERR_STRUCT;
            }
            uint32_t len = be32(fdt + off);
            uint32_t nameoff = be32(fdt + off + 4U);

            off += 8U;
            if (len > end - off) {
                return FDT_ERR_STRUCT;
            }
            const uint8_t *data = fdt + off;
            const char *name = prop_name(fdt, &h, nameoff);

            if (name == NULL) {
                return FDT_ERR_STRUCT;
            }
            off = align4(off + len);
            if (off > end) {
                return FDT_ERR_STRUCT;
            }
            apply_prop(&st[depth], name, data, len);
            continue;
        }

        if (token == FDT_END) {
            if (depth != -1) {
                return FDT_ERR_STRUCT;
            }
            break;
        }

        return FDT_ERR_STRUCT;   /* unknown token */
    }

    return (mm->nram == 0U) ? FDT_ERR_NO_MEMORY : FDT_OK;
}
