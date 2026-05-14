/* kernel/uart.c - minimal UART 16550-like driver for QEMU virt platform */

#include "uart.h"
#include <stdint.h>

#define UART0_BASE 0x10000000UL
#define UART_RBR (0x00)  // Receiver Buffer Register (read)
#define UART_THR (0x00)  // Transmitter Holding Register (write)
#define UART_LSR (0x05)  // Line Status Register
#define LSR_THRE (1 << 5) // Transmitter Holding Register Empty
#define LSR_DR   (1 << 0) // Data Ready (receiver has data)

/* Return pointer to a memory-mapped UART register */
#define UART_REG(offset) ((volatile uint8_t *)(UART0_BASE + (offset)))

static inline volatile uint8_t *uart_reg(unsigned offset){
	return (volatile uint8_t *)(UART0_BASE + offset);
}
/* Initialize UART (optional, but useful for completeness) */
void uart_init(void) {
	(void)uart_reg(0);
    // QEMU virt 默认 UART 已启用，无需配置波特率。
    // 如果是裸机硬件，可在此设置 LCR/DLL/IER 等寄存器。
}

/* Output one character (blocking) */
void uart_putc(int c) {
    while ((UART_REG(UART_LSR)[0] & LSR_THRE) == 0)
        ; // busy-wait

    UART_REG(UART_THR)[0] = (uint8_t)c;
}

/* Output string (blocking) */
void uart_puts(const char *s) {
    while (*s) {
        if (*s == '\n')
            uart_putc('\r');
        uart_putc(*s++);
    }
}

/* Check if UART has data available (non-blocking) */
int uart_has_data(void) {
    return (UART_REG(UART_LSR)[0] & LSR_DR) != 0;
}

/* Get UART LSR register value (for debugging) */
uint8_t uart_get_lsr(void) {
    return UART_REG(UART_LSR)[0];
}

/* Input one character (blocking) */
int uart_getc(void) {
    // 等待数据就绪（LSR bit 0 = DR）
    // 添加超时机制以避免无限等待（用于调试）
    uint64_t timeout = 0;
    while ((UART_REG(UART_LSR)[0] & LSR_DR) == 0) {
        timeout++;
        // 每 1000000 次循环输出一次调试信息（避免输出过多）
        if (timeout % 1000000 == 0) {
            // 可以在这里添加调试输出，但会干扰输入
        }
        // 注意：在实际实现中，这里应该无限等待
        // 但为了调试，可以添加超时检查
    }
    
    // 从接收缓冲区读取字符
    return (int)UART_REG(UART_RBR)[0];
}

/* Output integer as hex (for debugging) */
void uart_put_hex(uint64_t val) {
    const char *digits = "0123456789ABCDEF";
    uart_puts("0x");

    int started = 0;
    for (int i = (sizeof(val) * 8 - 4); i >= 0; i -= 4) {
        uint8_t nibble = (val >> i) & 0xF;
        if (nibble != 0 || started || i == 0) {  // 避免全0时不打印
            uart_putc(digits[nibble]);
            started = 1;
        }
    }
}

void uart_put_hex_fixed(uint64_t val) {
    const char *digits = "0123456789ABCDEF";
    uart_puts("0x");
    for (int i = (sizeof(val) * 8 - 4); i >= 0; i -= 4)
        uart_putc(digits[(val >> i) & 0xF]);
}


/* Output integer as decimal (for debugging) */
void uart_put_dec(int val) {
    char buf[32];
    int i = 0;
    if (val == 0) {
        uart_putc('0');
        return;
    }
    if (val < 0) {
        uart_putc('-');
        val = -val;
    }
    while (val && i < 31) {
        buf[i++] = '0' + (val % 10);
        val /= 10;
    }
    while (--i >= 0)
        uart_putc(buf[i]);
}

