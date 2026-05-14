// user/usys.S
// 用户态系统调用桩代码
// 每个系统调用生成一个函数，将系统调用号加载到 a7，执行 ecall，然后返回

#include "../include/syscall.h"

    .section .text
    .align 2

# 系统调用桩代码宏定义
# 用法：SYSCALL(name, num)
.macro SYSCALL name, num
    .global \name
\name:
    li a7, \num    # 加载系统调用号到 a7
    ecall          # 陷入内核
    ret            # 返回（返回值在 a0 中）
.endm

# 生成所有系统调用的底层桩代码
# 这些是直接调用 ecall 的底层接口
SYSCALL sys_exit,     SYS_EXIT
SYSCALL sys_getpid,   SYS_GETPID
SYSCALL sys_write,    SYS_WRITE
SYSCALL sys_read,     SYS_READ
SYSCALL sys_yield,    SYS_YIELD
SYSCALL sys_sleep,    SYS_SLEEP
SYSCALL sys_fork,     SYS_FORK
SYSCALL sys_wait,     SYS_WAIT
SYSCALL sys_kill,     SYS_KILL
SYSCALL sys_open,     SYS_OPEN
SYSCALL sys_close,    SYS_CLOSE
SYSCALL sys_sbrk,     SYS_SBRK
SYSCALL sys_ioctl,    SYS_IOCTL
SYSCALL sys_geterrno, SYS_GETERRNO
SYSCALL sys_exec,     SYS_EXEC

