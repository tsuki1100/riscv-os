#ifndef SYSCALL_H
#define SYSCALL_H

#include <stdint.h>
#include "riscv.h" 
#include "trap.h"
#include "proc.h"

// 系统调用框架定义

// 文件打开标志定义
#define O_RDONLY    0x0000  // 只读
#define O_WRONLY    0x0001  // 只写
#define O_RDWR      0x0002  // 读写
#define O_CREATE    0x0200  // 如果文件不存在则创建
#define O_TRUNC     0x0400  // 截断文件
#define O_APPEND    0x0800  // 追加模式
#define O_EXCL      0x1000  // 与 O_CREATE 一起使用，如果文件存在则失败

// 文件权限位
#define S_IRWXU     0700    // 用户读写执行
#define S_IRUSR     0400    // 用户读
#define S_IWUSR     0200    // 用户写
#define S_IXUSR     0100    // 用户执行
#define S_IRWXG     070     // 组读写执行
#define S_IRGRP     040     // 组读
#define S_IWGRP     020     // 组写
#define S_IXGRP     010     // 组执行
#define S_IRWXO     07      // 其他读写执行
#define S_IROTH     04      // 其他读
#define S_IWOTH     02      // 其他写
#define S_IXOTH     01      // 其他执行

// 系统调用号定义
#define SYS_EXIT    1
#define SYS_GETPID  2
#define SYS_WRITE   3
#define SYS_READ    4
#define SYS_YIELD   5
#define SYS_SLEEP   6
#define SYS_FORK    7
#define SYS_WAIT    8
#define SYS_KILL    9   // 发送信号
#define SYS_OPEN   10  // 打开文件
#define SYS_CLOSE  11  // 关闭文件
#define SYS_SBRK   12  // 调整堆大小
#define SYS_IOCTL  13  // 可变参数系统调用示例
#define SYS_GETERRNO 14  // 获取系统调用错误码
#define SYS_EXEC   15  // 执行用户态程序
#define SYS_UNLINK 16  // 删除文件
#define NSYSCALLS  17  // 系统调用总数

// 最大参数数量
#define MAX_SYSCALL_ARGS 6

// 最大参数长度（用于字符串和缓冲区）
#define MAXARG 1024

// 错误码定义
#define EINVAL  1  // 无效参数
#define EFAULT  2  // 无效地址
#define EPERM   3  // 权限不足
#define ENOSYS  4  // 系统调用未实现
#define EAGAIN  5  // 资源暂时不可用
#define EMFILE  6  // 进程打开的文件太多（文件描述符耗尽）
#define EBADF   7  // 错误的文件描述符
#define ENOMEM  8  // 内存不足
#define ENOENT  9  // 文件或路径不存在





// 权限级别定义
#define PERM_USER     0  // 普通用户
#define PERM_ADMIN    1  // 管理员
#define PERM_ROOT     2  // 超级用户

// 系统调用描述符
struct syscall_desc {
    int (*func)(struct trapframe *tf);  // 系统调用实现函数，接收 trapframe
    const char *name;       // 系统调用名称
    int arg_count;          // 参数个数（-1 表示可变参数）
    int arg_types[MAX_SYSCALL_ARGS];  // 参数类型：0=整数, 1=地址, 2=字符串
    int required_perm;      // 所需权限级别
    int min_args;           // 最小参数个数（用于可变参数）
};

// 系统调用表（在 syscall.c 中定义）
extern struct syscall_desc syscall_table[];

// 系统调用分发器
void syscall_dispatch(struct trapframe *tf);

// 参数提取辅助函数
int argint(struct trapframe *tf, int n, int *ip);
int argaddr(struct trapframe *tf, int n, uint64_t *ip);
int argstr(struct trapframe *tf, int n, char *buf, int max);
int get_syscall_arg(struct trapframe *tf, int n, long *arg);  // 通用参数获取函数
int get_user_string(pagetable_t pagetable, const char *user_str, char *buf, int max);
int get_user_buffer(pagetable_t pagetable, const void *user_ptr, void *buf, int size);
int put_user_buffer(pagetable_t pagetable, void *user_ptr, const void *buf, int size);

// 指针验证函数
int validate_user_ptr(pagetable_t pagetable, uint64_t addr, uint64_t len, int perm);
int validate_user_string(pagetable_t pagetable, uint64_t addr, int max_len);
int check_user_ptr(pagetable_t pagetable, const void *ptr, int size);  // 增强的指针验证

// 缓冲区保护函数
int safe_copyin(pagetable_t pagetable, char *dst, uint64_t srcva, uint64_t len, uint64_t max_len);
int safe_copyout(pagetable_t pagetable, uint64_t dstva, char *src, uint64_t len, uint64_t max_len);
int safe_copyinstr(pagetable_t pagetable, char *dst, uint64_t srcva, uint64_t max, int *actual_len);

// 权限检查增强
int check_file_permission(struct proc *p, int fd, int required_perm);
int check_process_operation_permission(struct proc *caller, struct proc *target, int operation);
int check_resource_limit(struct proc *p, int resource_type, int amount);

// 竞态条件防护
int atomic_validate_and_copy(pagetable_t pagetable, uint64_t addr, void *buf, int size, int perm);

// 错误处理函数
void set_syscall_error(int errno);
int get_syscall_error(void);

// 权限检查函数
int check_syscall_permission(int syscall_num);
int get_process_permission(void);
void set_process_permission(int perm);

// 用户内存访问函数
int copyin(pagetable_t pagetable, char *dst, uint64_t srcva, uint64_t len);
int copyout(pagetable_t pagetable, uint64_t dstva, char *src, uint64_t len);
int copyinstr(pagetable_t pagetable, char *dst, uint64_t srcva, uint64_t max);

// 系统调用实现函数声明
int sys_exit(struct trapframe *tf);
int sys_getpid(struct trapframe *tf);
int sys_write(struct trapframe *tf);
int sys_read(struct trapframe *tf);
int sys_yield(struct trapframe *tf);
int sys_sleep(struct trapframe *tf);
int sys_fork(struct trapframe *tf);
int sys_wait(struct trapframe *tf);
int sys_kill(struct trapframe *tf);
int sys_open(struct trapframe *tf);
int sys_close(struct trapframe *tf);
int sys_sbrk(struct trapframe *tf);
int sys_ioctl(struct trapframe *tf);  // 可变参数系统调用示例
int sys_geterrno(struct trapframe *tf);  // 获取系统调用错误码
int sys_exec(struct trapframe *tf);  // 执行用户态程序
int sys_unlink(struct trapframe *tf);  // 删除文件

#endif // SYSCALL_H

