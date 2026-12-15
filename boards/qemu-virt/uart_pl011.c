#include "uart_pl011.h"
#include "platform.h"
#include "hal/mmio.h"

#define UART_DR         (UART0_BASE + 0x000UL)
#define UART_FR         (UART0_BASE + 0x018UL)
#define UART_IBRD       (UART0_BASE + 0x024UL)
#define UART_FBRD       (UART0_BASE + 0x028UL)
#define UART_LCR_H      (UART0_BASE + 0x02CUL)
#define UART_CR         (UART0_BASE + 0x030UL)
#define UART_IMSC       (UART0_BASE + 0x038UL)
#define UART_ICR        (UART0_BASE + 0x044UL)

#define UART_FR_BUSY    (1U << 3)
#define UART_FR_TXFF    (1U << 5)

#define UART_LCR_FEN    (1U << 4)
#define UART_LCR_WLEN_8 (3U << 5)

#define UART_CR_UARTEN  (1U << 0)
#define UART_CR_TXE     (1U << 8)
#define UART_CR_RXE     (1U << 9)

static void uart_putc_raw(char c)
{
    while ((mmio_read32(UART_FR) & UART_FR_TXFF) != 0U) {
    }
    mmio_write32(UART_DR, (uint32_t)(uint8_t)c);
}

void uart_init(void)
{
    /* Disable UART before reconfiguring */
    mmio_write32(UART_CR, 0U);

    /* Wait until any pending transmission completes */
    while ((mmio_read32(UART_FR) & UART_FR_BUSY) != 0U) {
    }

    /* Clear all pending interrupts and mask all interrupt sources */
    mmio_write32(UART_ICR, 0x7FFU);
    mmio_write32(UART_IMSC, 0U);

    /* 115200 baud assuming 24 MHz UARTCLK: IBRD = 13, FBRD = 1 */
    mmio_write32(UART_IBRD, 13U);
    mmio_write32(UART_FBRD, 1U);

    /* 8-bit data, no parity, 1 stop bit, FIFO enabled */
    mmio_write32(UART_LCR_H, UART_LCR_WLEN_8 | UART_LCR_FEN);

    /* Enable UART, TX, and RX */
    mmio_write32(UART_CR, UART_CR_UARTEN | UART_CR_TXE | UART_CR_RXE);
}

void uart_putc(char c)
{
    if (c == '\n') {
        uart_putc_raw('\r');
    }
    uart_putc_raw(c);
}
