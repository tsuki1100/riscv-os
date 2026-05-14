#ifndef PROC_H
#define PROC_H

#include <stdint.h>
#include "riscv.h"  // 包含 pagetable_t 定义

#define NPROC 32    // 系统中进程的最大数量
#define PID_HASH_SIZE 64    // PID哈希表的大小
#define DEFAULT_RESOURCE_LIMIT 16    // 默认的资源限制
#define DEFAULT_RT_PRIORITY 10    // 实时进程的默认优先级（数值越小，优先级越高）
#define KSTACK_SIZE 4096    // 内核栈的大小
#define USTACK_SIZE 4096    // 用户栈的大小

enum procstate {  // 进程状态
    PROC_UNUSED = 0,  // 进程未使用
    PROC_USED,        // 进程已使用
    PROC_RUNNABLE,    // 进程可运行
    PROC_RUNNING,     // 进程正在运行
    PROC_SLEEPING,    // 进程正在睡眠
    PROC_ZOMBIE       // 进程已死亡
};

enum sched_class {  // 调度类别
    SCHED_CLASS_NORMAL = 0,  // 普通调度
    SCHED_CLASS_REALTIME = 1,  // 实时调度
};

struct spinlock {
    int locked;
    const char *name;
    uint64_t old_sstatus;  // 保存旧的中断状态
};

// 锁操作函数声明
void init_lock(struct spinlock *lk, const char *name);  // 添加这个声明
void acquire(struct spinlock *lk);
void release(struct spinlock *lk);

void check_killed(void);

struct context {  // 上下文   ra:返回地址，sp:栈指针，s0-s11:保存的寄存器
    uint64_t ra;
    uint64_t sp;
    uint64_t s0;
    uint64_t s1;
    uint64_t s2;
    uint64_t s3;
    uint64_t s4;
    uint64_t s5;
    uint64_t s6;
    uint64_t s7;
    uint64_t s8;
    uint64_t s9;
    uint64_t s10;
    uint64_t s11;
};

struct proc {  // 进程控制块PCB，每个进程都有一个PCB
    struct spinlock lock;              // 保护进程状态的自旋锁
    enum procstate state;              // 进程状态
    enum sched_class sched_class;      // 调度类别
    void *chan;                        // 睡眠等待的通道
    int killed;                        // 标记进程是否被killed
    int xstate;                        // 退出码
    int pid;                           // 进程唯一id
    int pgid;                          // 进程组id
    int resource_limit;                // 资源配额
    int resource_usage;                // 资源占用数
    struct proc *parent;
    struct proc *child_head;
    struct proc *sibling_next;         // 维护父子链表
    struct proc *runq_next;            // 供调度器维护就绪队列
    struct context context;            // CPU上下文
    void (*entry)(void);               // 进程入口函数
    void (*thread_func)(void *);       // 线程函数
    void *thread_arg;                  // 线程参数
    uint8_t kstack[KSTACK_SIZE];       // 内核栈
    uint8_t ustack[USTACK_SIZE];       // 用户栈
    uint64_t ustack_top;               // 用户栈顶部
    uint32_t kstack_guard;             // 检测栈溢出
    int priority;                      // 优先级
    int base_priority;                 // 基础优先级
    int time_slice;                    // 当前时间片长度
    int wait_ticks;                    // 等待时间
    int rt_priority;                   // 实时优先级
    int is_kernel_thread;              // 是否代表内核线程
    int permission_level;              // 权限级别：0=普通用户, 1=管理员, 2=超级用户
    uint64_t heap_start;               // 堆起始地址
    uint64_t heap_end;                 // 堆结束地址
    int fd_count;                      // 文件描述符数量
    int errno;                         // 系统调用错误码
    pagetable_t pagetable;             // 进程页表（用户态进程使用）
    char name[16];                     // 进程名称
};

extern struct proc *current_process;  // 当前CPU上正在运行的进程指针，用于调度器选择下一个要运行的进程 

// proc.c函数：
void proc_init(void);                                      // 初始化进程表、锁、pid哈希
struct proc *alloc_process(void);                          // 分配pcb
void free_process(struct proc *p);                         // 释放pcb
int create_process(void (*entry)(void));                   // 创建普通进程
int create_kernel_thread(void (*entry)(void *), void *arg);  // 创建内核线程
void exit_process(int status);                             // 退出进程
int wait_process(int *status);                             // 等待子进程退出
struct proc *find_process_by_pid(int pid);                 // 通过pid查找进程
void dump_process_table(void);                             // 打印进程表
void swtch(struct context *old, struct context *new);      // 进程切换
void context_switch(struct proc *oldp, struct proc *newp); // 上下文切换
void yield(void);                                          // 主动放弃CPU，让其他进程运行
void sleep(void *chan, struct spinlock *lk);               // 睡眠
void wakeup(void *chan);                                   // 唤醒
void scheduler_on_tick(void);                              // 时钟中断处理函数
int scheduler_need_resched(void);                          // 是否需要重新调度
void scheduler_set_priority(struct proc *p, int priority); // 设置优先级
void scheduler_set_realtime(struct proc *p, int enable, int rt_prio);  // 设置实时调度
void proc_set_resource_limit(struct proc *p, int limit);   // 设置资源限制
void scheduler_start(void);                                // 启动调度器
void fork_child_entry(void);
extern struct proc proc_table[NPROC];
#endif

