#include <stdint.h>
#include "user.h"
#include "../include/syscall.h"
#include "../include/errno.h"
//用户态库函数实现，包装系统调用


// 声明底层系统调用函数（在 usys.S 中定义）
extern int sys_fork(void);
extern int sys_exit(int);
extern int sys_wait(int *);
extern int sys_kill(int);
extern int sys_getpid(void);
extern int sys_open(const char *, int, int);
extern int sys_close(int);
extern int sys_read(int, void *, int);
extern int sys_write(int, const void *, int);
extern int sys_sbrk(int);
extern void sys_yield(void);
extern int sys_sleep(int);
extern int sys_ioctl(int, int, void *);
extern int sys_geterrno(void);
extern int sys_exec(const char *, uint64_t, uint64_t);



// 辅助函数：从系统调用获取错误码
static int get_error_code(void) {
    int err = sys_geterrno();
    return err > 0 ? err : EINVAL;  // 如果没有错误码，返回默认错误
}



int fork(void) {
    int ret = sys_fork();  // 调用底层系统调用
    if (ret < 0) {
        errno = get_error_code();  // 获取内核错误码
        return -1;
    }
    return ret;
}

int exit(int status) {
    sys_exit(status);
    // 不会返回
    __builtin_unreachable();
}

int wait(int *status) {
    int ret = sys_wait(status);
    if (ret < 0) {
        errno = get_error_code();
        return -1;
    }
    return ret;
}

int kill(int pid) {
    int ret = sys_kill(pid);
    if (ret < 0) {
        errno = get_error_code();
        return -1;
    }
    return ret;
}

int getpid(void) {
    return sys_getpid();
}

// 文件操作类

int open(const char *pathname, int flags, int mode) {
    int ret = sys_open(pathname, flags, mode);
    if (ret < 0) {
        errno = get_error_code();
        return -1;
    }
    return ret;
}

int close(int fd) {
    int ret = sys_close(fd);
    if (ret < 0) {
        errno = get_error_code();
        return -1;
    }
    return ret;
}

int read(int fd, void *buf, int count) {
    int ret = sys_read(fd, buf, count);
    if (ret < 0) {
        errno = get_error_code();
        return -1;
    }
    return ret;
}

int write(int fd, const void *buf, int count) {
    int ret = sys_write(fd, buf, count);
    if (ret < 0) {
        errno = get_error_code();
        return -1;
    }
    return ret;
}

// 内存管理类

void *sbrk(int increment) {
    int ret = sys_sbrk(increment);
    if (ret < 0) {
        errno = get_error_code();
        return (void *)-1;
    }
    return (void *)(uintptr_t)ret;  // 修复：使用 uintptr_t 进行类型转换
}

// 其他

void yield(void) {
    sys_yield();
}

int sleep(int ticks) {
    int ret = sys_sleep(ticks);
    if (ret < 0) {
        errno = get_error_code();
        return -1;
    }
    return ret;
}

int ioctl(int fd, int cmd, void *arg) {//可变参数系统调用，设备控制
    int ret = sys_ioctl(fd, cmd, arg);
    if (ret < 0) {
        errno = get_error_code();
        return -1;
    }
    return ret;
}

int geterrno(void) {//获取系统调用错误码
    return sys_geterrno();
}

int exec(const char *path, uint64_t elf_data, uint64_t elf_size) {
    int ret = sys_exec(path, elf_data, elf_size);
    if (ret < 0) {
        errno = get_error_code();
        return -1;
    }
    // exec 成功不会返回
    __builtin_unreachable();
}

// 辅助函数实现

void *memset(void *s, int c, size_t n) {//设置内存
    unsigned char *p = s;
    while (n--) {
        *p++ = (unsigned char)c;
    }
    return s;
}

void *memcpy(void *dest, const void *src, size_t n) {//复制内存
    unsigned char *d = dest;
    const unsigned char *s = src;
    while (n--) {
        *d++ = *s++;
    }
    return dest;
}

size_t strlen(const char *s) {//获取字符串长度
    size_t len = 0;
    while (*s++) {
        len++;
    }
    return len;
}

int strcmp(const char *s1, const char *s2) {//比较字符串
    while (*s1 && *s1 == *s2) {
        s1++;
        s2++;
    }
    return (unsigned char)*s1 - (unsigned char)*s2;
}

char *strcpy(char *dest, const char *src) {//复制字符串
    char *d = dest;
    while ((*d++ = *src++)) {
        ;
    }
    return dest;
}

// 打印函数（简化实现）

void puts(const char *s) {//打印一个字符串
    write(1, s, strlen(s));
    write(1, "\n", 1);
}

// printf 的简化实现（只支持基本格式）
// 注意：这是一个非常简化的实现，实际需要完整的格式化处理
void printf(const char *fmt, ...) {//格式化打印
    // 简化实现：直接输出格式字符串（不处理格式化参数）
    // 实际实现需要使用 va_list 处理可变参数
    write(1, fmt, strlen(fmt));
}

