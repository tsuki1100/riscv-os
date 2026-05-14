#ifndef USER_H
#define USER_H

#include <stddef.h>
#include <stdint.h>
#include "../include/errno.h"

// 进程控制类
int fork(void);//创建一个新进程
int exit(int status) __attribute__((noreturn));
int wait(int *status);
int kill(int pid);//向指定进程发送终止信号
int getpid(void);

// 文件操作类
int open(const char *pathname, int flags, int mode);//打开一个文件
int close(int fd);//关闭一个文件
int read(int fd, void *buf, int count);
int write(int fd, const void *buf, int count);//写入一个文件

// 内存管理类
void *sbrk(int increment);//调整堆大小

// 其他
void yield(void);
int sleep(int ticks);
int ioctl(int fd, int cmd, void *arg);//可变参数系统调用，设备控制
int geterrno(void);  // 获取系统调用错误码
int exec(const char *path, uint64_t elf_data, uint64_t elf_size);  // 执行用户态程序

// 辅助函数
void *memset(void *s, int c, size_t n);//设置内存
void *memcpy(void *dest, const void *src, size_t n);//复制内存
size_t strlen(const char *s);//获取字符串长度
int strcmp(const char *s1, const char *s2);//比较字符串
char *strcpy(char *dest, const char *src);//复制字符串

// 打印函数
void printf(const char *fmt, ...);//格式化打印
void puts(const char *s);//打印一个字符串

#endif // USER_H

