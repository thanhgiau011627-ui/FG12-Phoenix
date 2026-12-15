#ifndef FG12_KERNEL_CONSOLE_H
#define FG12_KERNEL_CONSOLE_H

#include "types.h"

/* Text output over board_putc(). Safe to call on boards without a console. */
void kputc(char c);
void kputs(const char *s);
void kput_hex(uint64_t val);   /* prints "0x" + 16 hex digits */

#endif /* FG12_KERNEL_CONSOLE_H */
