#ifndef FG12_QEMU_VIRT_UART_PL011_H
#define FG12_QEMU_VIRT_UART_PL011_H

#include "types.h"

void uart_init(void);
void uart_putc(char c);   /* translates '\n' to "\r\n" */

#endif /* FG12_QEMU_VIRT_UART_PL011_H */
