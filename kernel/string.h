#ifndef STRING_H
#define STRING_H
#include <stddef.h>  // 添加这行，包含 size_t 的定义
void* memset(void* dst, int c, unsigned int n);
void* memcpy(void* dst, const void* src, unsigned int n);
void* memmove(void* dst, const void* src, unsigned int n);
int strncmp(const char* s1, const char* s2, unsigned int n);
unsigned int strlen(const char* s);  // 添加声明
int strcmp(const char* s1, const char* s2);  // 添加声明
char* strcpy(char *dest, const char *src);
char* strncpy(char *dest, const char *src, size_t n);
#endif