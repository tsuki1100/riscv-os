#ifndef UART_H
#define UART_H

#include <stdint.h>

void uart_init(void);
void uart_putc(int c);
void uart_puts(const char *s);
int uart_getc(void);  // 从 UART 读取一个字符（阻塞）
int uart_has_data(void);  // 检查 UART 是否有数据可读（非阻塞）
uint8_t uart_get_lsr(void);  // 获取 UART LSR 寄存器值（用于调试）

void uart_put_hex(uint64_t val);
void uart_put_hex_fixed(uint64_t val);
void uart_put_dec(int val);

#endif

