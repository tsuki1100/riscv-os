#ifndef SBI_H
#define SBI_H

#include <stdint.h>
//定义RISCV的SBI,是S模式和M模式固件的通信接口

//SBI调用函数声明
long sbi_call(long ext, long fid, long arg0, long arg1, long arg2);
void sbi_set_timer(uint64_t time);

#endif


