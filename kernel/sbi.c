// kernel/sbi.c
// SBI 调用的简单封装

#include "sbi.h"

#define SBI_EXT_TIMER 0x54494D45     // "TIME" legacy extension ID
#define SBI_FUNC_SET_TIMER 0

long sbi_call(long ext, long fid, long arg0, long arg1, long arg2) {
    register long a0 asm("a0") = arg0;
    register long a1 asm("a1") = arg1;
    register long a2 asm("a2") = arg2;
    register long a6 asm("a6") = fid;
    register long a7 asm("a7") = ext;
    asm volatile("ecall"
                 : "+r"(a0)
                 : "r"(a1), "r"(a2), "r"(a6), "r"(a7)
                 : "memory");
    return a0;
}

void sbi_set_timer(uint64_t time) {
    sbi_call(SBI_EXT_TIMER, SBI_FUNC_SET_TIMER, (long)time, 0, 0);
}


