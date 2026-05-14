/* kernel/printf.c - small printf implementation for kernel
 *
 * Supports: %d %u %x %p %c %s %%
 * Prints into an intermediate buffer, then forwards to console_puts once.
 *
 * Implementation notes:
 * - numeric conversion is iterative (no recursion)
 * - avoids heavy features like floats, width/precision (keeps code small)
 * - uses local stack buffer (512 bytes) to minimize uart syscalls
 */
#include "printf.h"
#include "console.h"
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

static char digits[] = "0123456789abcdef";

/* convert unsigned integer to string in given base; returns length
   writes into outbuf in forward order (no null termination) */
static int utoa(uint64_t val, int base, char *outbuf, int outsize, int lowercase) {
    if (base < 2 || base > 16) return 0;
    char tmp[32];
    int ti = 0;
    if (val == 0) tmp[ti++] = '0';
    while (val && ti < (int)sizeof(tmp)) {
        uint64_t d = val % base;
        tmp[ti++] = (lowercase ? digits[d] : (digits[d] & ~0x20));
        val /= base;
    }
    int len = 0;
    /* reverse into outbuf */
    while (ti > 0 && len < outsize) {
        outbuf[len++] = tmp[--ti];
    }
    return len;
}

/* signed integer to string (base 10) */
static int itoa_dec(int64_t v, char *outbuf, int outsize) {
    if (v < 0) {
        /* write '-' and convert -v as unsigned */
        if (outsize <= 0) return 0;
        outbuf[0] = '-';
        int l = utoa((uint64_t)(- (uint64_t)v), 10, outbuf + 1, outsize - 1, 1);
        return (l > 0) ? l + 1 : 1;
    } else {
        return utoa((uint64_t)v, 10, outbuf, outsize, 1);
    }
}

/* vsnprintf: minimal implementation */
int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap) {
    if (size == 0) return 0;
    size_t pos = 0;
    const char *p = fmt;
    while (*p && pos + 1 < size) {
        if (*p != '%') {
            buf[pos++] = *p++;
            continue;
        }
        p++; /* skip '%' */
        if (*p == '%') {
            buf[pos++] = '%';
            p++;
            continue;
        }
        /* parse基本格式 */
        int long_flag = 0;
        if (*p == 'l') { // 支持简单的 %l*（如 %ld, %lu, %lx）
            long_flag = 1;
            p++;
        }
        /* parse basic format */
        char tmp[64];
        int len = 0;
        switch (*p) {
            case 'd': {
                if (long_flag) {
                    long v = va_arg(ap, long);
                    len = itoa_dec((int64_t)v, tmp, sizeof(tmp));
                } else {
                int v = va_arg(ap, int);
                len = itoa_dec((int64_t)v, tmp, sizeof(tmp));
                }
                break;
            }
            case 'u': {
                if (long_flag) {
                    unsigned long v = va_arg(ap, unsigned long);
                    len = utoa((uint64_t)v, 10, tmp, sizeof(tmp), 1);
                } else {
                unsigned v = va_arg(ap, unsigned);
                len = utoa((uint64_t)v, 10, tmp, sizeof(tmp), 1);
                }
                break;
            }
            case 'x': {
                if (long_flag) {
                    unsigned long v = va_arg(ap, unsigned long);
                    len = utoa((uint64_t)v, 16, tmp, sizeof(tmp), 1);
                } else {
                unsigned v = va_arg(ap, unsigned);
                len = utoa((uint64_t)v, 16, tmp, sizeof(tmp), 1);
                }
                break;
            }
            case 'p': {
                void *ptr = va_arg(ap, void *);
                uint64_t v = (uint64_t) (uintptr_t) ptr;
                /* prefix 0x */
                if (pos + 2 < size) {
                    buf[pos++] = '0';
                    buf[pos++] = 'x';
                }
                int written = utoa(v, 16, tmp, sizeof(tmp), 1);
                /* copy below */
                len = written;
                break;
            }
            case 'c': {
                int c = va_arg(ap, int);
                tmp[0] = (char)c;
                len = 1;
                break;
            }
            case 's': {
                const char *s = va_arg(ap, const char *);
                if (!s) s = "(null)";
                /* copy until '\0' or buffer full */
                for (len = 0; s[len] && (pos + len + 1) < size; ++len) {
                    buf[pos + len] = s[len];
                }
                pos += len;
                p++;
                continue;
            }
            default:
                /* unknown: print it literally */
                buf[pos++] = '%';
                if (pos + 1 < size) buf[pos++] = *p;
                p++;
                continue;
        }
        /* copy tmp into buf */
        for (int i = 0; i < len && pos + 1 < size; ++i) {
            buf[pos++] = tmp[i];
        }
        p++;
    }
    buf[pos] = '\0';
    return (int)pos;
}

/* snprintf wrapper */
int snprintf(char *buf, size_t size, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return r;
}

/* printf: formats into local buffer then prints once to reduce UART syscalls */
int printf(const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0) {
        console_puts(buf);
    }
    return n;
}

/* printf_color: prints using ANSI color (1;{color}m ... 0m) */
int printf_color(int ansi_color, const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0) {
        console_puts_color(buf, ansi_color);
    }
    return n;
}

