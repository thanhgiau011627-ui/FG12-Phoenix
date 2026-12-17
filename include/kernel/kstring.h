#ifndef FG12_KERNEL_KSTRING_H
#define FG12_KERNEL_KSTRING_H

#include "types.h"

/* Minimal byte-wise string helpers (no libc). Byte accesses only, so they are
 * safe on memory that is still mapped as Device (MMU off). */
size_t kstrlen(const char *s);
int    kstrcmp(const char *a, const char *b);
int    kmemcmp(const void *a, const void *b, size_t n);

#endif /* FG12_KERNEL_KSTRING_H */
