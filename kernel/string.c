#include "string.h"

void* memset(void* dst, int c, unsigned int n) {
    char* cdst = (char*)dst;
    for (unsigned int i = 0; i < n; i++) {
        cdst[i] = c;
    }
    return dst;
}

void* memcpy(void* dst, const void* src, unsigned int n) {
    char* cdst = (char*)dst;
    const char* csrc = (const char*)src;
    for (unsigned int i = 0; i < n; i++) {
        cdst[i] = csrc[i];
    }
    return dst;
}

void* memmove(void* dst, const void* src, unsigned int n) {
    char* cdst = (char*)dst;
    const char* csrc = (const char*)src;
    if (cdst < csrc) {
        for (unsigned int i = 0; i < n; i++) {
            cdst[i] = csrc[i];
        }
    } else {
        for (unsigned int i = n; i > 0; i--) {
            cdst[i - 1] = csrc[i - 1];
        }
    }
    return dst;
}

int strncmp(const char* s1, const char* s2, unsigned int n) {
    unsigned int i;
    for (i = 0; i < n; i++) {
        if (s1[i] != s2[i]) {
            return (unsigned char)s1[i] - (unsigned char)s2[i];
        }
        if (s1[i] == '\0') {
            return 0;
        }
    }
    return 0;
}

// strncpy 实现
char* strncpy(char *dest, const char *src, size_t n) {
    size_t i;
    
    for (i = 0; i < n && src[i] != '\0'; i++) {
        dest[i] = src[i];
    }
    for (; i < n; i++) {
        dest[i] = '\0';
    }
    
    return dest;
}

// 添加 strlen 函数
unsigned int strlen(const char* s) {
    unsigned int len = 0;
    while (s[len] != '\0') {
        len++;
    }
    return len;
}

// 添加 strcmp 函数
int strcmp(const char* s1, const char* s2) {
    while (*s1 && *s2 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    return (unsigned char)*s1 - (unsigned char)*s2;
}
// strcpy 实现
char* strcpy(char *dest, const char *src) {
    char *ptr = dest;
    while (*src != '\0') {
        *ptr++ = *src++;
    }
    *ptr = '\0';
    return dest;
}

