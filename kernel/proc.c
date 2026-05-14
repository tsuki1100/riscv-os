#include "proc.h"
#include "printf.h"
#include "riscv.h"
#include "mm.h"  
#include <string.h>
#include <limits.h>

#define PRIORITY_LEVELS 3     //优先级级别数 0最高 2最低
#define AGING_THRESHOLD 50    //等待50个时钟周期后提升优先级
// 添加在函数声明区域
void fork_child_entry(void);
static void schedule_next(void);                             //调度下一个进程
static void aging_update(void);                              //aging机制更新进程优先级
static struct proc *pick_next_proc(void);                    //选择下一个要运行的进程
static void make_runnable_locked(struct proc *p);            //将进程设置为可运行状态
void init_lock(struct spinlock *lk, const char *name);//初始化锁

static const int base_timeslices[PRIORITY_LEVELS] = {8, 4, 2};//每个优先级的时间片长度

struct proc proc_table[NPROC];          //进程表
static struct proc *pid_hash[PID_HASH_SIZE];   //PID哈希表
static struct spinlock proc_table_lock;        //保护进程表的自旋锁
static struct spinlock pid_lock;               //pid的自旋锁
static int next_pid = 1;                       //下一个可用的PID
static struct proc *init_process;              //初始进程
struct proc *current_process;                  //当前正在运行的进程
static struct context bootstrap_context;       //引导上下文
void proc_entry_stub(void);                    //进程入口桩函数，先运行这个函数
static volatile int preempt_flag = 0;          //抢占标志
static int last_sched_index = -1;              //上次调度时的索引

//校验优先级
static int clamp_priority(int prio) {
    if (prio < 0)
        return 0;
    if (prio >= PRIORITY_LEVELS)
        return PRIORITY_LEVELS - 1;
    return prio;
}

//根据优先级返回时间片长度
static int base_timeslice_for_priority(int prio) {
    prio = clamp_priority(prio);
    return base_timeslices[prio];
}

///获取锁
// 获取锁，并禁用中断
void acquire(struct spinlock *lk) {
    if (lk == 0) {
        return;
    }
    
    // 禁用中断
    uint64_t old_sstatus = r_sstatus();
    w_sstatus(old_sstatus & ~SSTATUS_SIE);
    
    // 保存旧的中断状态
    lk->old_sstatus = old_sstatus;
    
    while (__sync_lock_test_and_set(&lk->locked, 1) != 0) {
        // 自旋等待
    }
}

//释放锁
void release(struct spinlock *lk) {
    if (lk == 0) {
        printf("release ERROR: lock is NULL\n");
        return;
    }
    
    //printf("release DEBUG: releasing lock '%s' at 0x%lx, current PID=%d\n", 
          // lk->name ? lk->name : "unknown", (uint64_t)lk, current_process ? current_process->pid : -1);
    
    __sync_lock_release(&lk->locked);
    
    //printf("release DEBUG: released lock '%s'\n", lk->name ? lk->name : "unknown");
}

//初始化锁
void init_lock(struct spinlock *lk, const char *name) {
    lk->locked = 0;
    lk->name = name;
}

// 在 proc.c 中添加或修改以下函数

// 优先级调度：选择优先级最高的可运行进程，相同优先级时使用轮转调度
static struct proc *pick_next_proc(void) {
    // 减少调试输出，避免日志过多
    // printf("pick_next_proc: looking for runnable process...\n");
    
    static int last_picked_index = -1;  // 记录上次选择的进程索引，用于轮转
    
    struct proc *best = 0;
    int best_priority = PRIORITY_LEVELS;  // 初始化为最低优先级（数值越大优先级越低）
    int best_index = -1;
    
    // 第一遍：找到最高优先级
    for (int i = 0; i < NPROC; i++) {
        struct proc *p = &proc_table[i];
        if (p->state == PROC_RUNNABLE && p->pid > 0) {
            if (p->priority < best_priority) {
                best_priority = p->priority;
            }
        }
    }
    
    // 如果没有找到可运行进程
    if (best_priority == PRIORITY_LEVELS) {
        // printf("pick_next_proc: no runnable process found\n");
        return 0;
    }
    
    // 第二遍：在最高优先级的进程中，使用轮转调度选择
    // 从上次选择的下一个位置开始查找
    int start = (last_picked_index + 1) % NPROC;
    int current = start;
    
    do {
        struct proc *p = &proc_table[current];
        
        if (p->state == PROC_RUNNABLE && p->pid > 0 && p->priority == best_priority) {
            best = p;
            best_index = current;
            break;  // 找到第一个符合条件的进程
        }
        
        current = (current + 1) % NPROC;
    } while (current != start);
    
    // 如果没找到（理论上不应该发生），回退到简单查找
    if (!best) {
        for (int i = 0; i < NPROC; i++) {
            struct proc *p = &proc_table[i];
            if (p->state == PROC_RUNNABLE && p->pid > 0 && p->priority == best_priority) {
                best = p;
                best_index = i;
                break;
            }
        }
    }
    
    if (best) {
        // printf("pick_next_proc: found process PID=%d, priority=%d\n", 
        //        best->pid, best_priority);
        
        acquire(&best->lock);
        best->state = PROC_RUNNING;
        best->wait_ticks = 0;
        release(&best->lock);
        
        last_picked_index = best_index;
        return best;
    }
    
    // printf("pick_next_proc: no runnable process found\n");
    return 0;
}

//aging机制更新进程优先级
static void aging_update(void) {
    acquire(&proc_table_lock);
    for (int i = 0; i < NPROC; i++) {
        struct proc *p = &proc_table[i];
        if (p->state == PROC_RUNNABLE) {
            p->wait_ticks++;
            if (p->wait_ticks >= AGING_THRESHOLD && p->priority > 0) {
                p->priority--;
                p->wait_ticks = 0;
            }
        }
    }
    release(&proc_table_lock);
}

//将进程设置为可运行状态
static void make_runnable_locked(struct proc *p) {
    p->state = PROC_RUNNABLE;
    p->time_slice = base_timeslice_for_priority(p->priority);  //重置运行时长
    p->wait_ticks = 0;
}

//计算PID的哈希索引
static inline int pid_hash_index(int pid) {
    return pid % PID_HASH_SIZE;
}

//将进程插入PID哈希表
static void pid_hash_insert(struct proc *p) {
    acquire(&pid_lock);
    int idx = pid_hash_index(p->pid);
    p->sibling_next = pid_hash[idx];
    pid_hash[idx] = p;
    release(&pid_lock);
}

//从PID哈希表中删除进程
static void pid_hash_remove(struct proc *p) {
    acquire(&pid_lock);
    int idx = pid_hash_index(p->pid);
    struct proc **cur = &pid_hash[idx];
    while (*cur) {
        if (*cur == p) {
            *cur = p->sibling_next;
            break;
        }
        cur = &(*cur)->sibling_next;
    }
    release(&pid_lock);
}

//分配一个新的PID
static int allocate_pid(void) {
    acquire(&pid_lock);
    int pid = next_pid++;
    if (next_pid <= 0)
        next_pid = 1;
    release(&pid_lock);
    return pid;
}

//初始化进程表、锁、pid哈希表
void proc_init(void) {
    init_lock(&proc_table_lock, "proc_table");
    init_lock(&pid_lock, "pid");

    memset(pid_hash, 0, sizeof(pid_hash));
    for (int i = 0; i < NPROC; i++) {      //清空所有PROC
        struct proc *p = &proc_table[i];
        char lock_name[16];
        snprintf(lock_name, sizeof(lock_name), "proc_%d", i);
        init_lock(&p->lock, lock_name);
        p->state = PROC_UNUSED;
        p->pid = 0;
        p->parent = 0;
        p->child_head = 0;
        p->sibling_next = 0;
        p->runq_next = 0;
        p->resource_limit = DEFAULT_RESOURCE_LIMIT;
        p->resource_usage = 0;
        p->entry = 0;
        p->thread_func = 0;
        p->thread_arg = 0;
        p->priority = 1;
        p->base_priority = 1;
        p->time_slice = base_timeslice_for_priority(p->priority);
        p->wait_ticks = 0;
        p->sched_class = SCHED_CLASS_NORMAL;
        p->rt_priority = DEFAULT_RT_PRIORITY;
        p->is_kernel_thread = 0;
        p->name[0] = '\0';
    }
    init_process = 0;
    current_process = 0;
}

//将子进程添加到父进程的子进程链表
static void add_child(struct proc *parent, struct proc *child) {
    if (!parent)
        return;
    child->sibling_next = parent->child_head;
    parent->child_head = child;
}

//从父进程的子进程链表中删除子进程
static void remove_child(struct proc *parent, struct proc *child) {
    if (!parent)
        return;
    struct proc **cur = &parent->child_head;
    while (*cur) {
        if (*cur == child) {
            *cur = child->sibling_next;
            break;
        }
        cur = &(*cur)->sibling_next;
    }
    child->sibling_next = 0;
}

//分配一个新的进程
struct proc *alloc_process(void) {
    acquire(&proc_table_lock);

    for (int i = 0; i < NPROC; i++) {
        struct proc *p = &proc_table[i];
        if (p->state == PROC_UNUSED) {
            acquire(&p->lock);

            p->state = PROC_USED;
            p->pid = allocate_pid();
            p->pgid = p->pid;
            p->killed = 0;
            p->xstate = 0;
            p->chan = 0;
            p->parent = 0;
            p->child_head = 0;
            p->entry = 0;
            p->thread_func = 0;
            p->thread_arg = 0;
            p->resource_usage = 0;
            p->sibling_next = 0;
            p->kstack_guard = 0xCAFEBABE;
            *(uint32_t *)p->kstack = p->kstack_guard;
            memset(p->ustack, 0, sizeof(p->ustack));
            p->ustack_top = (uint64_t)(p->ustack + USTACK_SIZE);
            memset(&p->context, 0, sizeof(p->context));
            p->context.sp = (uint64_t)(p->kstack + KSTACK_SIZE);
            p->priority = 1;
            p->base_priority = 1;
            p->time_slice = base_timeslice_for_priority(p->priority);
            p->wait_ticks = 0;
            p->sched_class = SCHED_CLASS_NORMAL;
            p->rt_priority = DEFAULT_RT_PRIORITY;
            p->is_kernel_thread = 0;
            p->permission_level = 0;
            p->heap_start = 0;
            p->heap_end = 0;
            p->fd_count = 3;
            p->errno = 0;
            p->pagetable = 0;
            
            release(&p->lock);

            release(&proc_table_lock);

            pid_hash_insert(p);

            return p;
        }
    }
    
    printf("alloc_process: no free slots\n");
    release(&proc_table_lock);
    return 0;
}
//释放进程
void free_process(struct proc *p) {
    pid_hash_remove(p);
    acquire(&p->lock);
    // 如果进程有页表，释放它
    if (p->pagetable) {
        destroy_pagetable_full(p->pagetable);
        p->pagetable = 0;
    }
    p->state = PROC_UNUSED;
    p->pid = 0;
    p->pgid = 0;
    p->parent = 0;
    p->child_head = 0;
    p->entry = 0;
    p->thread_func = 0;
    p->thread_arg = 0;
    p->name[0] = '\0';
    memset(p->kstack, 0, sizeof(p->kstack));
    memset(p->ustack, 0, sizeof(p->ustack));
    release(&p->lock);
}

//通过PID查找进程
struct proc *find_process_by_pid(int pid) {
    acquire(&pid_lock);
    int idx = pid_hash_index(pid);
    struct proc *cur = pid_hash[idx];
    while (cur) {
        if (cur->pid == pid) {
            release(&pid_lock);
            return cur;
        }
        cur = cur->sibling_next;
    }
    release(&pid_lock);
    return 0;
}

//查看进程是否被杀死
void check_killed(void) {
    struct proc *p = current_process;
    if (p && p->killed) {
        exit_process(-1);
    }
}

//检查是否可以创建子进程
static int can_create_child(struct proc *parent) {
    if (!parent)
        return 1;
    return parent->resource_usage < parent->resource_limit;
}

//创建一个新的普通进程
int create_process(void (*entry)(void)) {
    if (current_process && !can_create_child(current_process))
        return -1;

    struct proc *np = alloc_process();
    if (np == 0)
        return -1;

    if (current_process) {
        acquire(&current_process->lock);
        add_child(current_process, np);
        np->parent = current_process;
        np->pgid = current_process->pgid;
        current_process->resource_usage++;
        release(&current_process->lock);
    } else if (!init_process) {
        init_process = np;
        // 对于第一个进程，仅记录为 init_process，等待 scheduler_start()
        // 通过上下文切换正式运行，避免 current_process 过早指向该进程。
    }

    np->entry = entry;
    np->thread_func = 0;
    np->thread_arg = 0;
    np->is_kernel_thread = 0;
    np->sched_class = SCHED_CLASS_NORMAL;
    np->rt_priority = DEFAULT_RT_PRIORITY;
    snprintf(np->name, sizeof(np->name), "proc%d", np->pid);
    np->context.ra = (uint64_t)proc_entry_stub;
    np->context.sp = (uint64_t)(np->kstack + KSTACK_SIZE);
    np->state = PROC_RUNNABLE;
    release(&np->lock);
    return np->pid;
}


//创建一个新的内核线程
int create_kernel_thread(void (*entry)(void *), void *arg) {
    if (!entry)//入口函数不能为空
        return -1;
    if (current_process && !can_create_child(current_process))//当前进程不能为空且不能创建子进程
        return -1;
    struct proc *np = alloc_process();//分配一个新的进程
    if (np == 0)
        return -1;

    if (current_process) {
        acquire(&current_process->lock);
        add_child(current_process, np);
        np->parent = current_process;
        np->pgid = current_process->pgid;
        current_process->resource_usage++;
        release(&current_process->lock);
    } else if (!init_process) {
        init_process = np;
        current_process = np;
    }

    np->entry = 0;
    np->thread_func = entry;
    np->thread_arg = arg;
    np->is_kernel_thread = 1;
    np->sched_class = SCHED_CLASS_NORMAL;
    np->rt_priority = DEFAULT_RT_PRIORITY;
    snprintf(np->name, sizeof(np->name), "kthread%d", np->pid);
    np->context.ra = (uint64_t)proc_entry_stub;
    np->context.sp = (uint64_t)(np->kstack + KSTACK_SIZE);
    np->state = PROC_RUNNABLE;
    release(&np->lock);
    return np->pid;
}

//将子进程重新添加到init_process的子进程链表
static void reparent_children(struct proc *p) {
    struct proc *child = p->child_head;
    while (child) {
        struct proc *next = child->sibling_next;
        remove_child(p, child);
        if (init_process) {
            add_child(init_process, child);
            child->parent = init_process;
        } else {
            child->parent = 0;
        }
        child = next;
    }
}

//退出进程
void exit_process(int status) {
    struct proc *p = current_process;
    if (p == 0)
        return;

    acquire(&p->lock);
    p->xstate = status;
    p->state = PROC_ZOMBIE;
    release(&p->lock);

    reparent_children(p);

    if (p->parent) {
        acquire(&p->parent->lock);
        p->parent->resource_usage--;
        release(&p->parent->lock);
    }

    schedule_next();
}

//等待子进程退出
int wait_process(int *status) {
    struct proc *parent = current_process;
    if (parent == 0)
        return -1;

    for (;;) {
        int found_child = 0;
        acquire(&proc_table_lock);
        for (int i = 0; i < NPROC; i++) {
            struct proc *p = &proc_table[i];
            if (p->parent != parent)
                continue;
            found_child = 1;
            acquire(&p->lock);
            if (p->state == PROC_ZOMBIE) {
                int pid = p->pid;
                if (status)
                    *status = p->xstate;
                remove_child(parent, p);
                release(&p->lock);
                free_process(p);
                release(&proc_table_lock);
                return pid;
            }
            release(&p->lock);
        }
        release(&proc_table_lock);
        if (!found_child)
            return -1;
        // 没有僵尸子进程但仍有子进程存在，主动让出 CPU
        yield();
    }
}

// 在条件变量 chan 上睡眠，调用者必须持有 lk
// 典型用法（伪代码）：
//   acquire(lk);
//   while (!条件满足)
//       sleep(chan, lk);
//   ... 条件满足后的操作 ...
//   release(lk);
//
// sleep 会在内部：
//   1. 设置当前进程的 chan 和状态为 SLEEPING
//   2. 释放 lk
//   3. 调度到其他进程
//   4. 被唤醒后重新获取 lk 并返回
// 这样可以避免 lost wakeup 问题。
void sleep(void *chan, struct spinlock *lk) {//睡眠
    struct proc *p = current_process;
    if (p == 0 || lk == 0)
        return;

    // 持有进程锁，保证对 p->state 和 p->chan 的修改与 wakeup 原子
    acquire(&p->lock);

    // 在睡眠前释放传入的锁，避免死锁
    // 注意：调用者的典型模式是 while (!条件) sleep(chan, lk)，
    // 因此醒来后会重新检查条件。
    release(lk);

    // 设置睡眠原因并标记为 SLEEPING
    p->chan = chan;
    p->state = PROC_SLEEPING;

    // 在将当前进程切换出去前必须释放进程锁，否则 wakeup() 在尝试
    // 获取该锁时会被阻塞，导致生产者/消费者等场景出现死锁。
    release(&p->lock);

    // 调度其他进程运行，当前进程将不会再次运行，直到被 wakeup
    schedule_next();

    // 被唤醒后，重新获取进程锁以安全地清除睡眠原因
    acquire(&p->lock);
    p->chan = 0;
    release(&p->lock);

    // 重新获取调用者传入的锁，恢复到 sleep 前的锁语义
    acquire(lk);

    if (p->killed) {
        release(lk);
        exit_process(-1);
    }
}

// 唤醒所有在指定 chan 上睡眠的进程
// 典型用法（伪代码）：
//   acquire(lk);
//   ... 修改与条件相关的共享状态 ...
//   wakeup(chan);
//   release(lk);
//
// 保证在持有保护该条件的锁时调用 wakeup，可以避免 lost wakeup。
void wakeup(void *chan) {//唤醒
    if (chan == 0)
        return;

    acquire(&proc_table_lock);
    for (int i = 0; i < NPROC; i++) {
        struct proc *p = &proc_table[i];
        if (p == current_process)
            continue;
        acquire(&p->lock);
        if (p->state == PROC_SLEEPING && p->chan == chan) {
            // 将睡眠进程标记为 RUNNABLE，并重置其时间片和等待时间
            make_runnable_locked(p);
        }
        release(&p->lock);
    }
    release(&proc_table_lock);
}

// 子进程的入口点
// 在 proc.c 中添加这个函数
void fork_child_entry(void) {
    struct proc *p = current_process;
    if (p == 0) {
        printf("fork_child_entry: no current process\n");
        return;
    }
    exit_process(0);
}

//打印进程表
void dump_process_table(void) {
    acquire(&proc_table_lock);
    printf("PID\tSTATE\tPPID\tPGID\tNAME\n");
    for (int i = 0; i < NPROC; i++) {
        struct proc *p = &proc_table[i];
        if (p->state == PROC_UNUSED)
            continue;
        const char *state = "";
        switch (p->state) {
        case PROC_USED: state = "USED"; break;
        case PROC_RUNNABLE: state = "RUNNABLE"; break;
        case PROC_RUNNING: state = "RUNNING"; break;
        case PROC_SLEEPING: state = "SLEEPING"; break;
        case PROC_ZOMBIE: state = "ZOMBIE"; break;
        default: state = "UNKNOWN"; break;
        }
        int ppid = p->parent ? p->parent->pid : -1;
        printf("%d\t%s\t%d\t%d\t%s\n", p->pid, state, ppid, p->pgid, p->name);
    }
    release(&proc_table_lock);
}

void proc_entry_stub(void) {
    struct proc *p = current_process;
    if (p) {
        printf("proc_entry_stub: process %d starting\n", p->pid);
        
        // 如果是 fork 的子进程，直接返回（fork_child_entry 已处理）
        if (p->entry && strncmp(p->name, "child_of_", 9) == 0) {
            printf("proc_entry_stub: fork child, calling entry\n");
            p->entry();
            exit_process(0);
        }
        
        if (p->thread_func) {
            p->thread_func(p->thread_arg);
        } else if (p->entry) {
            p->entry();
        } else {
            printf("proc_entry_stub: no function to execute\n");
        }
    }
    
    exit_process(-1);
}

//栈溢出panic
static void panic_kstack(struct proc *p) {
    printf("PANIC: kernel stack overflow detected (pid=%d)\n", p ? p->pid : -1);
    for (;;)
        ;
}

//检查栈溢出
static int check_kstack_guard(struct proc *p) {
    if (!p)
        return 1;
    uint32_t guard = *(uint32_t *)p->kstack;
    if (guard != p->kstack_guard)
        panic_kstack(p);
    return 1;
}

//上下文切换
void context_switch(struct proc *oldp, struct proc *newp) {
    // 减少调试输出，避免日志刷屏
    // printf("context_switch DEBUG: switching from %d to %d\n", 
    //        oldp ? oldp->pid : -1, newp ? newp->pid : -1);
    
    if (oldp == newp) {
        // 避免切换到同一个进程
        return;
    }
    
    if (oldp) {
        check_kstack_guard(oldp);
    }
    
    uint64_t sstatus = r_sstatus();
    w_sstatus(sstatus & ~SSTATUS_SIE);
    
    // 切换页表
    extern pagetable_t kernel_pagetable;
    if (newp && newp->pagetable) {
        uint64_t satp = MAKE_SATP(newp->pagetable);
        w_satp(satp);
        sfence_vma();
    } else {
        uint64_t satp = MAKE_SATP(kernel_pagetable);
        w_satp(satp);
        sfence_vma();
    }
    
    struct context *oldctx = oldp ? &oldp->context : &bootstrap_context;
    
    current_process = newp;
    swtch(oldctx, &newp->context);
    
    // 当再次被调度时，从这里继续执行
    current_process = oldp;
    
    w_sstatus(sstatus);
}

//设置进程优先级
void scheduler_set_priority(struct proc *p, int priority) {
    if (!p)
        return;
    priority = clamp_priority(priority);
    acquire(&p->lock);
    p->priority = priority;
    p->base_priority = priority;
    p->time_slice = base_timeslice_for_priority(priority);
    release(&p->lock);
}

//设置实时调度
void scheduler_set_realtime(struct proc *p, int enable, int rt_prio) {
    if (!p)
        return;
    acquire(&p->lock);
    if (enable) {
        p->sched_class = SCHED_CLASS_REALTIME;
        p->rt_priority = (rt_prio < 0) ? 0 : rt_prio;
    } else {
        p->sched_class = SCHED_CLASS_NORMAL;
        p->rt_priority = DEFAULT_RT_PRIORITY;
    }
    release(&p->lock);
}

//设置资源限制
void proc_set_resource_limit(struct proc *p, int limit) {
    if (!p)
        return;
    if (limit <= 0)
        limit = DEFAULT_RESOURCE_LIMIT;
    acquire(&p->lock);
    p->resource_limit = limit;
    if (p->resource_usage > p->resource_limit)
        p->resource_usage = p->resource_limit;
    release(&p->lock);
}

//调度下一个进程
static void schedule_next(void) {
    struct proc *next = pick_next_proc();
    if (!next) {
        current_process = 0;
        for (;;)
            asm volatile("wfi");
    }
    struct proc *old = current_process;
    context_switch(old, next);
}


// 修复 yield 函数
void yield(void) {
    // 减少调试输出，避免日志刷屏
    // printf("yield DEBUG: entering yield()\n");
    
    struct proc *p = current_process;
    if (!p) {
        printf("yield ERROR: current_process is NULL\n");
        return;
    }
    
    // printf("yield DEBUG: process %d yielding CPU\n", p->pid);
    
    acquire(&p->lock);
    if (p->state == PROC_RUNNING) {
        p->state = PROC_RUNNABLE;
    }
    release(&p->lock);
    
    // 选择下一个进程
    struct proc *next = pick_next_proc();
    
    if (!next) {
        // 没有其他可运行进程，继续运行当前进程
        acquire(&p->lock);
        p->state = PROC_RUNNING;
        release(&p->lock);
        return;
    }
    
    // 只有当切换到不同进程时才切换
    if (next != p) {
        // printf("yield DEBUG: switching from PID=%d to PID=%d\n", p->pid, next->pid);
        context_switch(p, next);
    }
}

//时钟中断处理函数
void scheduler_on_tick(void) {
    struct proc *p = current_process;
    if (p && p->state == PROC_RUNNING) {
        if (--p->time_slice <= 0) {
            p->time_slice = base_timeslice_for_priority(p->priority);
            preempt_flag = 1;
        }
    }
    aging_update();
}

//是否需要重新调度
int scheduler_need_resched(void) {
    if (preempt_flag) {
        preempt_flag = 0;
        return 1;
    }
    return 0;
}

// 从“引导上下文”（当前没有正在运行的进程）启动调度器。
// 典型调用点：内核初始化完成后，main() 创建第一个进程，然后调用 scheduler_start()。
// 该函数内部调用 schedule_next()，选出第一个 RUNNABLE 进程并切换过去，
// 后续切换都由 yield()/exit_process()/sleep()/时钟中断驱动。
void scheduler_start(void) {//启动调度器
    schedule_next();
}

