#include "kernel/console.h"
#include "hal/board.h"

void kputc(char c)
{
    board_putc(c);
}

void kputs(const char *s)
{
    if (s == NULL) {
        return;
    }
    while (*s != '\0') {
        kputc(*s++);
    }
}

void kput_hex(uint64_t val)
{
    static const char hex_digits[] = "0123456789abcdef";

    kputs("0x");
    for (int shift = 60; shift >= 0; shift -= 4) {
        kputc(hex_digits[(val >> (uint32_t)shift) & 0xFU]);
    }
}
