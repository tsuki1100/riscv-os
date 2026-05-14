#ifndef CONSOLE_H
#define CONSOLE_H

#include <stddef.h>

void console_init(void);
void console_putc(int c);
void console_puts(const char *s);
void clear_screen(void);
void goto_xy(int row,int col);
void console_puts_color(const char *s ,int ansi_color);

void console_flush(void);

#endif

