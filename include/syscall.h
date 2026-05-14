#ifndef SYSCALL_H
#define SYSCALL_H
//用户态系统调用号定义

//系统调用号定义
#define SYS_EXIT    1
#define SYS_GETPID  2
#define SYS_WRITE   3
#define SYS_READ    4
#define SYS_YIELD   5
#define SYS_SLEEP   6
#define SYS_FORK    7
#define SYS_WAIT    8
#define SYS_KILL    9
#define SYS_OPEN   10
#define SYS_CLOSE  11
#define SYS_SBRK   12
#define SYS_IOCTL  13
#define SYS_GETERRNO 14
#define SYS_EXEC   15

//错误码定义
#define EINVAL  1  // 无效参数
#define EFAULT  2  // 无效地址
#define EPERM   3  // 权限不足
#define ENOSYS  4  // 系统调用未实现
#define EAGAIN  5  // 资源暂时不可用

#endif 

