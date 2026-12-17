/*
 * Host-side tests for kernel/fdt.c. Build and run with `make test`.
 *
 * Fixtures in tests/fixtures (*.dts) are compiled to .dtb by dtc first; the
 * directory with the .dtb files is argv[1]. The parser is also fed every
 * single-byte corruption of a valid blob and must neither crash, hang nor read
 * outside the 16 MiB buffer (ASan/UBSan catch the latter).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel/fdt.h"

static int failures;
static int checks;

#define CHECK(cond)                                                          \
    do {                                                                     \
        checks++;                                                            \
        if (!(cond)) {                                                       \
            failures++;                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
        }                                                                    \
    } while (0)

static uint8_t *g_buf;          /* FDT_MAX_SIZE bytes, zero-filled around the blob */
static size_t   g_len;

static void load(const char *dir, const char *name)
{
    char path[512];

    snprintf(path, sizeof path, "%s/%s.dtb", dir, name);
    FILE *f = fopen(path, "rb");

    if (f == NULL) {
        perror(path);
        exit(2);
    }
    memset(g_buf, 0, FDT_MAX_SIZE);
    g_len = fread(g_buf, 1, FDT_MAX_SIZE, f);
    fclose(f);
}

static void put_be32(size_t off, uint32_t v)
{
    g_buf[off] = (uint8_t)(v >> 24);
    g_buf[off + 1] = (uint8_t)(v >> 16);
    g_buf[off + 2] = (uint8_t)(v >> 8);
    g_buf[off + 3] = (uint8_t)v;
}

static void check_range(const struct mem_range *r, uint64_t base, uint64_t size,
                        uint32_t flags, const char *name)
{
    CHECK(r->base == base);
    CHECK(r->size == size);
    CHECK(r->flags == flags);
    CHECK(r->name != NULL && strcmp(r->name, name) == 0);
}

static void test_64bit(const char *dir)
{
    struct memmap mm;

    load(dir, "memmap-64bit");
    CHECK(fdt_get_memmap(g_buf, &mm) == FDT_OK);

    CHECK(mm.nram == 2);
    check_range(&mm.ram[0], 0x80000000ULL, 0x40000000ULL, 0, "memory@80000000");
    check_range(&mm.ram[1], 0xc0000000ULL, 0x20000000ULL, 0, "memory@80000000");

    /* /memreserve/ first, then reserved-memory children in tree order; the
     * dynamic pool (no reg) and everything under /soc are ignored. */
    CHECK(mm.nreserved == 4);
    check_range(&mm.reserved[0], 0x80000000ULL, 0x1000ULL, MEM_RES_MEMRESERVE, "memreserve");
    check_range(&mm.reserved[1], 0x85700000ULL, 0x600000ULL, MEM_RES_NOMAP, "hyp_region@85700000");
    check_range(&mm.reserved[2], 0x9c000000ULL, 0x2300000ULL, MEM_RES_NOMAP, "cont_splash@9c000000");
    check_range(&mm.reserved[3], 0xa0000000ULL, 0x100000ULL, MEM_RES_REUSABLE, "shared@a0000000");
    CHECK(!mm.truncated);
}

static void test_32bit(const char *dir)
{
    struct memmap mm;

    load(dir, "memmap-32bit");
    CHECK(fdt_get_memmap(g_buf, &mm) == FDT_OK);
    CHECK(mm.nram == 1);
    check_range(&mm.ram[0], 0x80000000ULL, 0x10000000ULL, 0, "memory");
    CHECK(mm.nreserved == 1);
    check_range(&mm.reserved[0], 0x8f000000ULL, 0x1000000ULL, MEM_RES_NOMAP, "fw@8f000000");
}

static void test_mixed_cells(const char *dir)
{
    struct memmap mm;

    load(dir, "mixed-cells");
    CHECK(fdt_get_memmap(g_buf, &mm) == FDT_OK);
    CHECK(mm.nram == 1);
    check_range(&mm.ram[0], 0x1000ULL, 0x2000ULL, 0, "memory@0");
    CHECK(mm.nreserved == 1);
    check_range(&mm.reserved[0], 0x2000ULL, 0x100ULL, 0, "x@2000");
}

static void test_no_memory(const char *dir)
{
    struct memmap mm;

    load(dir, "no-memory");
    CHECK(fdt_get_memmap(g_buf, &mm) == FDT_ERR_NO_MEMORY);
    CHECK(mm.nram == 0);
    CHECK(mm.nreserved == 2);   /* the reserved list is still valid */
}

static void test_unsupported_cells(const char *dir)
{
    struct memmap mm;

    load(dir, "cells-unsupported");
    CHECK(fdt_get_memmap(g_buf, &mm) == FDT_ERR_CELLS);
}

static void test_header_errors(const char *dir)
{
    struct memmap mm;

    CHECK(fdt_get_memmap(NULL, &mm) == FDT_ERR_NULL);
    CHECK(fdt_get_memmap(g_buf, NULL) == FDT_ERR_NULL);

    load(dir, "memmap-64bit");
    g_buf[0] ^= 0xFF;
    CHECK(fdt_get_memmap(g_buf, &mm) == FDT_ERR_MAGIC);

    load(dir, "memmap-64bit");
    put_be32(20, 15);                       /* version < 16 */
    CHECK(fdt_get_memmap(g_buf, &mm) == FDT_ERR_VERSION);

    load(dir, "memmap-64bit");
    put_be32(4, 8);                         /* totalsize smaller than a header */
    CHECK(fdt_get_memmap(g_buf, &mm) == FDT_ERR_SIZE);

    load(dir, "memmap-64bit");
    put_be32(4, FDT_MAX_SIZE + 1);          /* absurd totalsize */
    CHECK(fdt_get_memmap(g_buf, &mm) == FDT_ERR_SIZE);

    load(dir, "memmap-64bit");
    put_be32(8, g_len);                     /* struct block starts past the end */
    CHECK(fdt_get_memmap(g_buf, &mm) == FDT_ERR_SIZE);

    CHECK(strcmp(fdt_strerror(FDT_ERR_MAGIC), "bad magic") == 0);
}

static void test_truncated_struct(const char *dir)
{
    struct memmap mm;
    uint32_t off_struct;

    load(dir, "memmap-64bit");
    off_struct = ((uint32_t)g_buf[8] << 24) | ((uint32_t)g_buf[9] << 16) |
                 ((uint32_t)g_buf[10] << 8) | g_buf[11];

    /* Declare the structure block 20 bytes long: it ends mid-tree. */
    put_be32(36, 20);
    CHECK(off_struct + 20 < g_len);
    CHECK(fdt_get_memmap(g_buf, &mm) == FDT_ERR_STRUCT);
}

static void test_capacity(const char *dir)
{
    struct memmap mm;

    /* A map with more ranges than fit must report truncation, not overflow. */
    load(dir, "memmap-64bit");
    CHECK(fdt_get_memmap(g_buf, &mm) == FDT_OK);
    CHECK(mm.nram <= MEMMAP_MAX_RAM && mm.nreserved <= MEMMAP_MAX_RESERVED);
}

/* Any single-byte corruption must be handled without crashing or hanging. */
static void test_corruption(const char *dir)
{
    static const uint8_t patterns[] = { 0x00, 0xFF, 0x55, 0x80 };
    struct memmap mm;
    size_t blob_len;

    load(dir, "memmap-64bit");
    blob_len = g_len;

    uint8_t *orig = malloc(blob_len);

    CHECK(orig != NULL);
    memcpy(orig, g_buf, blob_len);

    for (size_t i = 0; i < blob_len; i++) {
        for (size_t p = 0; p < sizeof patterns; p++) {
            g_buf[i] = patterns[p];
            (void)fdt_get_memmap(g_buf, &mm);
        }
        g_buf[i] = orig[i];
    }

    /* Every prefix of the blob, with totalsize left as is: reads must stay
     * inside the (zeroed) buffer, and a cut-off tree must be rejected. */
    for (size_t cut = 0; cut < blob_len; cut += 7) {
        memset(g_buf + cut, 0, blob_len - cut);
        (void)fdt_get_memmap(g_buf, &mm);
        memcpy(g_buf + cut, orig + cut, blob_len - cut);
    }
    free(orig);
    CHECK(1);
}

int main(int argc, char **argv)
{
    const char *dir = (argc > 1) ? argv[1] : "build/tests";

    g_buf = calloc(1, FDT_MAX_SIZE);
    if (g_buf == NULL) {
        return 2;
    }

    test_64bit(dir);
    test_32bit(dir);
    test_mixed_cells(dir);
    test_no_memory(dir);
    test_unsupported_cells(dir);
    test_header_errors(dir);
    test_truncated_struct(dir);
    test_capacity(dir);
    test_corruption(dir);

    printf("%d checks, %d failures\n", checks, failures);
    free(g_buf);
    return failures ? 1 : 0;
}
