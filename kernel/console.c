#include "uart.h"
#include "console.h"
#include <stdint.h>

typedef struct{
	volatile int locked;
}spinlock_t;

static inline void spin_init(spinlock_t *lk) { lk -> locked =0; }

/* acquire: busy-wait using atomic test-and-set */
static inline void spin_acquire(spinlock_t *lk) {
    while (__sync_lock_test_and_set(&lk->locked, 1)) {
        /* spin: could add pause instruction if desired */
        for (volatile int i = 0; i < 100; ++i) { } /* small backoff */
    }
}

/* release */
static inline void spin_release(spinlock_t *lk) {
    __sync_lock_release(&lk->locked);
}

static spinlock_t console_lock;

void console_init(void){
	spin_init(&console_lock);
	uart_init();
}

/* single-char thread-safe */
void console_putc(int c) {
    spin_acquire(&console_lock);
    uart_putc(c);
    spin_release(&console_lock);
}

/* string output - acquire once for whole string for less contention */
void console_puts(const char *s) {
    spin_acquire(&console_lock);
    uart_puts(s);
    spin_release(&console_lock);
}

void console_flush(void) {
    /* no-op for minimal polling UART */
    (void)0;
}

/* ANSI clear screen */
void clear_screen(void) {
    /* ESC[2J clears screen. ESC[H moves cursor to home */
    spin_acquire(&console_lock);
    uart_puts("\x1B[2J\x1B[H");
    spin_release(&console_lock);
}

/* goto (1-based row, col) */
void goto_xy(int row, int col) {
    char buf[32];
    /* format: ESC[row;colH   */
    /* build small string; we call uart under lock */
    int n = 0;
    buf[n++] = '\x1B';
    buf[n++] = '[';
    /* convert row */
    int r = row;
    char tmp[12];
    int ti = 0;
    if (r == 0) tmp[ti++] = '0';
    while (r) {
        tmp[ti++] = '0' + (r % 10);
        r /= 10;
    }
    while (ti--) buf[n++] = tmp[ti];
    buf[n++] = ';';
    int c = col;
    ti = 0;
    if (c == 0) tmp[ti++] = '0';
    while (c) {
        tmp[ti++] = '0' + (c % 10);
        c /= 10;
    }
    while (ti--) buf[n++] = tmp[ti];
    buf[n++] = 'H';
    buf[n] = '\0';

    spin_acquire(&console_lock);
    uart_puts(buf);
    spin_release(&console_lock);
}

/* small helper to print colored string (ansi color codes 30..37 etc.) */
void console_puts_color(const char *s, int ansi_color) {
    spin_acquire(&console_lock);
    char seq[16];
    /* e.g. ESC[1;31m  - bright red if ansi_color=31 */
    int i = 0;
    seq[i++] = '\x1B';
    seq[i++] = '[';
    seq[i++] = '1';
    seq[i++] = ';';
    /* convert ansi_color */
    int c = ansi_color;
    char tmp[4];
    int ti = 0;
    if (c == 0) tmp[ti++] = '0';
    while (c) { tmp[ti++] = '0' + (c % 10); c /= 10; }
    while (ti--) seq[i++] = tmp[ti];
    seq[i++] = 'm';
    seq[i] = '\0';
    uart_puts(seq);
    uart_puts(s);
    uart_puts("\x1B[0m"); /* reset */
    spin_release(&console_lock);
}

