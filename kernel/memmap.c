#include "kernel/memmap.h"
#include "kernel/console.h"

static void print_range(const char *label, unsigned idx, const struct mem_range *r)
{
    kputs(label);
    kputc((char)('0' + (idx / 10U) % 10U));
    kputc((char)('0' + idx % 10U));
    kputs("]: ");
    kput_hex(r->base);
    kputs(" + ");
    kput_hex(r->size);
    if (r->flags & MEM_RES_NOMAP) {
        kputs(" no-map");
    }
    if (r->flags & MEM_RES_REUSABLE) {
        kputs(" reusable");
    }
    if (r->name != NULL) {
        kputc(' ');
        kputs(r->name);
    }
    kputc('\n');
}

void memmap_dump(const struct memmap *mm)
{
    uint64_t total = 0;

    for (unsigned i = 0; i < mm->nram; i++) {
        print_range("ram[", i, &mm->ram[i]);
        total += mm->ram[i].size;
    }
    kputs("ram total: ");
    kput_hex(total);
    kputc('\n');

    for (unsigned i = 0; i < mm->nreserved; i++) {
        print_range("reserved[", i, &mm->reserved[i]);
    }
    if (mm->truncated) {
        kputs("memmap: some ranges did not fit and were dropped\n");
    }
}
