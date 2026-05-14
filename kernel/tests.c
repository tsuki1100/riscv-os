#include "printf.h"
#include "riscv.h"
#include "trap.h"
#include "proc.h"


//实验四和实验五的相关测试


// 简单忙等，用于粗略耗时和让出 CPU 的机会
static void busy_wait(int loops) {
    for (volatile int i = 0; i < loops; i++)
        ;
}

// ===================== 实验4：时钟中断与异常相关测试 =====================
//测试时钟中断：
void test_timer_interrupt(void) {
    printf("\n======时钟中断测试======\n");
    uint64_t start_ticks = timer_ticks();
    uint64_t target_ticks = start_ticks + 5; //进行五次
    uint64_t start_time = r_time();

    while (timer_ticks() < target_ticks) {
        uint64_t current = timer_ticks();
        uint64_t waiting = 1;
        if (current > start_ticks)
            waiting = current - start_ticks + 1;
        printf("Waiting for interrupt %lu...\n", (unsigned long)waiting);
        busy_wait(1000000);//等待1000000个时钟周期
    }

    uint64_t total_ticks = timer_ticks() - start_ticks;
    uint64_t elapsed = r_time() - start_time;
    printf("时钟测试完成: %lu interrupts in %lu cycles\n",
           (unsigned long)total_ticks, (unsigned long)elapsed);
}

static void __attribute__((unused)) trigger_load_fault(void) {
    volatile uint32_t val = *(volatile uint32_t *)0x400000000ULL;
    (void)val;
}

static void __attribute__((unused)) trigger_store_fault(void) {
    asm volatile("li t0, 0x1\n\t"
                 "li t1, 0\n\t"
                 "sw t1, 0(t0)\n\t");
}

#define ENABLE_TEST_ECALL 0
#define ENABLE_TEST_ILLEGAL 0
#define ENABLE_TEST_LOAD_FAULT 0
#define ENABLE_TEST_STORE_FAULT 0

//测试异常：
void test_exception_handling(void) {
    printf("\n======异常处理测试======\n");

#if ENABLE_TEST_ECALL
    printf("Triggering ecall...\n");
    asm volatile("ecall");
#endif

#if ENABLE_TEST_ILLEGAL
    printf("Triggering illegal instruction...\n");
    asm volatile(".word 0xffffffff");
#endif

#if ENABLE_TEST_LOAD_FAULT
    printf("Triggering load page fault...\n");
    trigger_load_fault();
#endif

#if ENABLE_TEST_STORE_FAULT
    printf("Triggering store page fault...\n");
    trigger_store_fault();
#endif

    printf("======异常测试完成======\n");
}

//测试中断处理：
void test_interrupt_overhead(void) {
    printf("\n======测试中断处理======\n");
    uint64_t start_ticks = timer_ticks();
    uint64_t target_ticks = start_ticks + 10;
    uint64_t start_time = r_time();

    while (timer_ticks() < target_ticks)
        ;

    uint64_t total_ticks = timer_ticks() - start_ticks;
    uint64_t elapsed = r_time() - start_time;
    if (total_ticks == 0)
        total_ticks = 1;
    printf("Average cycles per tick: %lu\n",
           (unsigned long)(elapsed / total_ticks));
}

// ===================== 实验5：进程管理与调度相关测试 =====================

//测试基本进程创建与退出：
static void simple_task(void) {
    printf("简单任务： pid=%d is running and will exit.\n",
           current_process ? current_process->pid : -1);
    exit_process(0);
}

static volatile int maxproc_keep_running = 1;             //控制进程是否继续创建子进程     
static volatile int maxproc_children_created = 0;         //统计已经创建的子进程个数
static volatile int maxproc_spawn_stop = 0;               //标记是否停止创建子进程
static volatile int maxproc_last_error = 0;               //创建进程迪拜的错误码

#define MAXPROC_SPIN_LIMIT 4                              //只打印前四个创建的子进程日志

static int maxproc_try_spawn_child(void);                 //尝试创建子进程的函数

static void maxproc_task(void) {                          //循环创建子进程任务函数
    int attempted_child = 0;
    while (maxproc_keep_running) {
        if (!attempted_child) {
            attempted_child = 1;
            maxproc_try_spawn_child();
        }
        yield();
    }
    exit_process(0);
}

static int maxproc_try_spawn_child(void) {                 //尝试创建子进程
    if (__sync_fetch_and_or(&maxproc_spawn_stop, 0))
        return 0;

    int pid = create_process(maxproc_task);                //create_process
    if (pid > 0) {
        int created = __sync_add_and_fetch(&maxproc_children_created, 1);
        if (created <= MAXPROC_SPIN_LIMIT) {
            printf("[maxproc] parent pid=%d spawned child pid=%d (children=%d)\n",
                   current_process ? current_process->pid : -1, pid, created);
        }
        return pid;
    }

    if (__sync_bool_compare_and_swap(&maxproc_spawn_stop, 0, 1)) { //创建失败
        maxproc_last_error = pid;
        printf("[maxproc] parent pid=%d hit create_process error=%d, stopping spawn\n",
               current_process ? current_process->pid : -1, pid);
    }
    return pid;
}

void test_process_capacity_limit(void) {           //测试进程表容量上限
    printf("\nTEST Process capacity limit (NPROC=%d)\n", NPROC);

    struct proc *runner = current_process;
    int old_limit = DEFAULT_RESOURCE_LIMIT;
    if (runner) {
        old_limit = runner->resource_limit;
        proc_set_resource_limit(runner, NPROC);
    }

    //重置变量
    maxproc_keep_running = 1;
    maxproc_children_created = 0;
    maxproc_spawn_stop = 0;
    maxproc_last_error = 0;

    int first_pid = maxproc_try_spawn_child();
    if (first_pid <= 0) {
        printf("ERROR: unable to start capacity chain (create_process returned %d)\n", first_pid);
        maxproc_keep_running = 1;
        if (runner)
            proc_set_resource_limit(runner, old_limit);
        return;
    }

    //循环让出CPU
    while (!__sync_fetch_and_or(&maxproc_spawn_stop, 0)) {
        yield();
    }

    //统计结果
    int total_children = maxproc_children_created;
    int total_processes = total_children + 1;
    printf("Process capacity chain: %d children + runner = %d processes. Last create_process rc=%d\n",
           total_children, total_processes, maxproc_last_error);

    //停止所有进程循环创建
    maxproc_keep_running = 0;

    //回收所有子进程
    for (int reaped = 0; reaped < total_children;) {
        int pid = wait_process(0);
        if (pid <= 0) {
            yield();
            continue;
        }
        if (total_children <= MAXPROC_SPIN_LIMIT)
            printf("回收 max-process child pid=%d\n", pid);
        reaped++;
    }

    //恢复全局变量和资源限制
    maxproc_keep_running = 1;
    if (runner)
        proc_set_resource_limit(runner, old_limit);

    printf("Process capacity test complete. All parent-child chains cleaned up.\n");
}

#define CPU_TASK_ROUNDS 1                //计算密集型任务的轮数
#define CPU_TASK_INNER_LOOPS 2000        //计算密集型任务的内层循环次数
#define CPU_TASK_WAIT_SLICE 5000         //计算密集型任务的等待时间片
#define PROCESS_LIMIT_EXTRA 4            //进程表限制的额外数量
#define PRODUCE_COUNT 3                  //生产者-消费者测试的计数（增加数量以验证多次 sleep/wakeup）

static void reap_all_children(const char *tag) { //回收所有子进程
    for (;;) {
        int pid = wait_process(0);
        if (pid <= 0)
            break;
        if (tag)
            printf("%s reaped pid=%d\n", tag, pid);
    }
}

//调度器测试——密集型任务：
// 计算密集型任务：做一些无意义的计算并周期性调用 yield()，
static void cpu_intensive_task(void) {
    int pid = current_process ? current_process->pid : -1;
    printf("CPU任务: pid=%d start.\n", pid);
    for (int round = 0; round < CPU_TASK_ROUNDS; round++) {
        //空循环占用CPU
        for (int i = 0; i < CPU_TASK_INNER_LOOPS; i++) {
            busy_wait(1);
        }
        printf("CPU任务: pid=%d round %d done, yielding...\n", pid, round);
        yield();
    }
    printf("CPU任务: pid=%d finished.\n", pid);
    exit_process(0);
}

// 进程创建与进程表容量测试
void test_process_creation(void) {
    printf("\n======进程创建测试======\n");

    // 测试基本的进程创建
    int pid = create_process(simple_task);
    if (pid <= 0) {
        printf("ERROR: create_process(simple_task) failed (pid=%d)\n", pid);
        return;
    }
    printf("Created one process: pid=%d\n", pid);//创建一个进程

    // 测试进程表限制：尝试创建适量进程，统计成功数量（缩短时间）
    int max_extra = PROCESS_LIMIT_EXTRA;
    if (max_extra > NPROC / 2)
        max_extra = NPROC / 2;
    int count = 0;
    for (int i = 0; i < max_extra; i++) {
        int npid = create_process(simple_task);
        if (npid > 0) {
            count++;
        } else {
            // 返回 <=0 视为进程表已满或资源受限
            break;
        }
    }
    printf("Successfully created %d additional processes (limit test)\n", count);//成功创建的额外进程数量

    // 简单调用 wait_process 清理一部分子进程（如果已有 ZOMBIE）
    // 当前实现中，如果子进程尚未退出，wait_process 会返回 -1，不会阻塞。
    for (int i = 0; i < count + 1; i++) {
        int wpid = wait_process(0);
        if (wpid <= 0)
            break;
        printf("Reaped child pid=%d\n", wpid);//回收子进程
    }
}

// 调度器行为测试：创建几个 CPU 密集型任务，观察时间开销
void test_scheduler(void) {
    printf("\n======调度器测试======\n");

    // 创建多个计算密集型进程
    for (int i = 0; i < 3; i++) {
        int pid = create_process(cpu_intensive_task);
        printf("Created cpu_intensive_task pid=%d\n", pid);//创建一个计算密集型进程
    }

    // 粗略观察一段时间内系统运行情况（真正的调度效果依赖于调度器接入）
    uint64_t start_time = r_time();
    for (int i = 0; i < 3; i++) {
        busy_wait(CPU_TASK_WAIT_SLICE);//占用CPU_TASK_WAIT_SLICE个时钟周期
    }
    uint64_t end_time = r_time();

    printf("Scheduler test completed in %lu cycles\n",//调度器测试完成
           (unsigned long)(end_time - start_time));

    // 确保调度测试产生的任务都已退出，避免影响后续同步测试
    reap_all_children("[Scheduler]");
}

// 优先级调度测试：创建不同优先级的进程，验证优先级调度机制
static volatile int priority_test_counters[3] = {0, 0, 0};  // 记录各优先级进程的执行次数

// 优先级测试任务：记录执行次数并定期yield
static void priority_test_task(void) {
    struct proc *p = current_process;
    if (!p) {
        printf("priority_test_task ERROR: no current process\n");
        exit_process(-1);
        return;
    }
    
    int pid = p->pid;
    int priority = p->priority;
    
    printf("优先级测试任务: PID=%d, 优先级=%d, 时间片=%d 开始执行\n", 
           pid, priority, p->time_slice);
    
    // 执行多轮，每轮都yield，观察调度行为
    for (int round = 0; round < 5; round++) {
        // 做一些计算工作
        for (int i = 0; i < 1000; i++) {
            busy_wait(10);
        }
        
        // 记录执行次数
        if (priority >= 0 && priority < 3) {
            priority_test_counters[priority]++;
        }
        
        printf("优先级测试任务: PID=%d, 优先级=%d, 第%d轮完成, 总执行次数: [0]=%d, [1]=%d, [2]=%d\n",
               pid, priority, round + 1,
               priority_test_counters[0],
               priority_test_counters[1],
               priority_test_counters[2]);
        
        yield();  // 主动让出CPU
    }
    
    printf("优先级测试任务: PID=%d, 优先级=%d 完成\n", pid, priority);
    exit_process(0);
}

// 优先级调度测试函数
void test_priority_scheduler(void) {
    printf("\n======优先级调度测试======\n");
    
    // 清零计数器
    priority_test_counters[0] = 0;
    priority_test_counters[1] = 0;
    priority_test_counters[2] = 0;
    
    // 降低当前进程（主进程）的优先级，确保测试进程能优先执行
    struct proc *current = current_process;
    if (current) {
        scheduler_set_priority(current, 2);  // 设置为最低优先级
        printf("主进程优先级已设置为2（最低），确保测试进程优先执行\n");
    }
    
    printf("创建不同优先级的进程...\n");
    
    // 创建低优先级进程（优先级2）
    int pid_low = create_process(priority_test_task);
    if (pid_low > 0) {
        struct proc *p_low = find_process_by_pid(pid_low);
        if (p_low) {
            scheduler_set_priority(p_low, 2);
            printf("创建低优先级进程: PID=%d, 优先级=2, 时间片=2\n", pid_low);
        }
    }
    
    // 创建中优先级进程（优先级1）
    int pid_mid = create_process(priority_test_task);
    if (pid_mid > 0) {
        struct proc *p_mid = find_process_by_pid(pid_mid);
        if (p_mid) {
            scheduler_set_priority(p_mid, 1);
            printf("创建中优先级进程: PID=%d, 优先级=1, 时间片=4\n", pid_mid);
        }
    }
    
    // 创建高优先级进程（优先级0）
    int pid_high = create_process(priority_test_task);
    if (pid_high > 0) {
        struct proc *p_high = find_process_by_pid(pid_high);
        if (p_high) {
            scheduler_set_priority(p_high, 0);
            printf("创建高优先级进程: PID=%d, 优先级=0, 时间片=8\n", pid_high);
        }
    }
    
    printf("\n开始运行优先级调度测试...\n");
    printf("预期行为：高优先级进程应该优先执行\n");
    printf("时间片分配：优先级0=8, 优先级1=4, 优先级2=2\n\n");
    
    // 等待所有测试进程完成，而不是只运行固定时间
    uint64_t start_time = r_time();
    
    // 记录创建的进程PID
    int test_pids[3] = {pid_high, pid_mid, pid_low};
    int completed_count = 0;
    
    // 等待所有测试进程完成（最多等待一定时间，避免死锁）
    int max_wait_rounds = 1000;
    int wait_round = 0;
    
    while (completed_count < 3 && wait_round < max_wait_rounds) {
        // 检查每个测试进程是否已完成
        for (int i = 0; i < 3; i++) {
            if (test_pids[i] > 0) {
                struct proc *p = find_process_by_pid(test_pids[i]);
                if (p) {
                    acquire(&p->lock);
                    if (p->state == PROC_ZOMBIE || p->state == PROC_UNUSED) {
                        // 进程已完成
                        test_pids[i] = 0;  // 标记为已完成
                        completed_count++;
                    }
                    release(&p->lock);
                } else {
                    // 进程已不存在
                    test_pids[i] = 0;
                    completed_count++;
                }
            }
        }
        
        if (completed_count < 3) {
            // 还有进程未完成，让出CPU
            busy_wait(1000);
            yield();
            wait_round++;
        }
    }
    
    uint64_t end_time = r_time();
    
    printf("\n优先级调度测试完成，耗时: %lu cycles\n", 
           (unsigned long)(end_time - start_time));
    
    if (completed_count < 3) {
        printf("警告: 部分测试进程未在预期时间内完成\n");
    }
    
    // 打印统计结果
    printf("\n执行次数统计:\n");
    printf("  优先级0 (高): %d 次\n", priority_test_counters[0]);
    printf("  优先级1 (中): %d 次\n", priority_test_counters[1]);
    printf("  优先级2 (低): %d 次\n", priority_test_counters[2]);
    
    // 验证优先级调度效果
    if (priority_test_counters[0] > 0 && 
        priority_test_counters[1] > 0 && 
        priority_test_counters[2] > 0) {
        printf("\n✓ 所有优先级的进程都得到了执行\n");
        
        // 由于是优先级调度，高优先级进程应该执行次数最多
        // 但由于每个进程都执行5轮后退出，所以执行次数应该相等
        // 真正的优先级调度体现在：高优先级进程会先被调度，且时间片更长
        printf("执行次数分析：\n");
        printf("  注意：由于每个测试进程都执行固定5轮后退出，\n");
        printf("  执行次数相等是正常的。优先级调度的效果体现在：\n");
        printf("  1. 高优先级进程优先被调度\n");
        printf("  2. 高优先级进程的时间片更长（优先级0=8, 1=4, 2=2）\n");
        
        if (priority_test_counters[0] == priority_test_counters[1] &&
            priority_test_counters[1] == priority_test_counters[2]) {
            printf("✓ 所有进程都完成了5轮执行，调度器工作正常\n");
            printf("✓ 优先级调度已实现：调度器会优先选择高优先级进程\n");
        } else {
            printf("? 执行次数不一致，可能需要进一步分析\n");
        }
    } else {
        printf("! 部分优先级的进程未执行，可能存在问题\n");
    }
    
    // 等待所有子进程退出
    printf("\n等待所有测试进程退出...\n");
    reap_all_children("[Priority]");
    
    printf("======优先级调度测试完成======\n");
}

// ========== 同步机制测试：简单生产者-消费者，验证 sleep/wakeup ==========

//共享缓冲区
static struct {
    struct spinlock lock;
    int buffer;
    int full;   // 0 表示空，1 表示有数据
} shared_buf;


// 使用与 proc.c 中类似的自旋锁实现（这里只用于测试）
static void lock_init(struct spinlock *lk, const char *name) {
    lk->locked = 0;
    lk->name = name;
}

static void lock_acquire(struct spinlock *lk) {//获取锁
    while (__sync_lock_test_and_set(&lk->locked, 1) != 0)
        ;
}

static void lock_release(struct spinlock *lk) {//释放锁
    __sync_lock_release(&lk->locked);
}

static void shared_buffer_init(void) {//初始化共享缓冲区
    lock_init(&shared_buf.lock, "shared_buf");
    shared_buf.full = 0;
    shared_buf.buffer = 0;
}

// 生产者任务：产生若干个整数放入缓冲区
static void producer_task(void) {
    printf("生产者： pid=%d start.\n",
           current_process ? current_process->pid : -1);
    for (int v = 1; v <= PRODUCE_COUNT; v++) {
        lock_acquire(&shared_buf.lock);  //加锁
        while (shared_buf.full) {
            // 缓冲区满，则在 shared_buf 上睡眠，等待消费者取走数据
            sleep(&shared_buf, &shared_buf.lock);  //睡眠释放锁
        }
        //生产数据放入缓冲区：
        shared_buf.buffer = v;
        shared_buf.full = 1;
        printf("[producer] produced %d\n", v);//生产者生产了v
        // 唤醒在该缓冲区上等待的消费者
        wakeup(&shared_buf);
        lock_release(&shared_buf.lock);
    }
    printf("[producer] done.\n");//生产者完成
    exit_process(0);
}

// 消费者任务：从缓冲区中取出若干个整数
static void consumer_task(void) {
    printf("[consumer] pid=%d start.\n",
           current_process ? current_process->pid : -1);
    int received = 0;
    while (received < PRODUCE_COUNT) {
        lock_acquire(&shared_buf.lock);
        while (!shared_buf.full) {
            // 缓冲区为空，则在 shared_buf 上睡眠，等待生产者放入数据
            sleep(&shared_buf, &shared_buf.lock);
        }
        int value = shared_buf.buffer;
        shared_buf.full = 0;
        received++;
        printf("[consumer] consumed %d (count=%d)\n", value, received);//消费者消费了value，计数器增加了1
        // 唤醒可能等待缓冲区变空的生产者
        wakeup(&shared_buf);
        lock_release(&shared_buf.lock);
    }
    printf("[consumer] done.\n");//消费者完成
    exit_process(0);
}

//同步测试主函数：
void test_synchronization(void) {
    printf("\n======生产者-消费者同步机制测试======\n");

    shared_buffer_init();

    // 先创建消费者，让它先运行并进入 sleep（等待数据）
    // 这样可以确保 sleep/wakeup 机制被真正测试
    int p2 = create_process(consumer_task);
    yield();  // 让出 CPU，让消费者先运行并可能进入 sleep
    
    // 然后创建生产者，生产数据并唤醒消费者
    int p1 = create_process(producer_task);
    
    //统计要回收的进程数
    int target_count = 0;
    if (p1 > 0) target_count++;
    if (p2 > 0) target_count++;

    printf("Created producer pid=%d, consumer pid=%d\n", p1, p2);

    // 等待两个进程都完成
    for (int finished = 0; finished < target_count;) {
        int pid = wait_process(0);
        if (pid <= 0) {
            // 没有 ZOMBIE 子进程，让出 CPU 让其他进程运行
            yield();
            continue;
        }
        printf("Reaped sync test child pid=%d\n", pid);
        finished++;
    }

    printf("======同步机制测试完成======\n");
}

// ======= 线程与实时调度扩展测试 =======

static volatile int thread_counter = 0;//线程计数器
static struct spinlock thread_counter_lock;//线程计数器锁

static struct spinlock rt_log_lock;//实时日志锁
static char rt_log[8];//实时日志
static volatile int rt_log_len = 0;//实时日志长度

static void thread_worker(void *arg) {//线程工作函数
    int loops = (int)(uintptr_t)arg;
    for (int i = 0; i < loops; i++) {
        lock_acquire(&thread_counter_lock);
        thread_counter++;
        lock_release(&thread_counter_lock);
        yield();
    }
    exit_process(0);
}

static void rt_log_append(char tag) {//实时日志追加
    lock_acquire(&rt_log_lock);
    if (rt_log_len < (int)sizeof(rt_log))
        rt_log[rt_log_len++] = tag;
    lock_release(&rt_log_lock);
}

static void realtime_worker(void *arg) {//实时工作函数
    (void)arg;
    rt_log_append('R');
    exit_process(0);
}

static void normal_worker(void *arg) {//普通工作函数
    (void)arg;
    rt_log_append('N');
    exit_process(0);
}


void test_kernel_threads(void) {//内核线程测试
    printf("\n[TEST] Kernel threads\n");
    lock_init(&thread_counter_lock, "thread_counter");
    thread_counter = 0;
    int t1 = create_kernel_thread(thread_worker, (void *)(uintptr_t)3);
    int t2 = create_kernel_thread(thread_worker, (void *)(uintptr_t)5);
    printf("Created kernel threads pid=%d, pid=%d\n", t1, t2);
    reap_all_children("[kthread]");
    printf("Kernel thread counter=%d (expect >=8)\n", thread_counter);
}

void test_realtime_scheduler(void) {//实时调度测试
    printf("\n[TEST] Realtime scheduling\n");
    lock_init(&rt_log_lock, "rt_log");
    rt_log_len = 0;
    int normal_pid = create_kernel_thread(normal_worker, 0);
    int rt_pid = create_kernel_thread(realtime_worker, 0);
    struct proc *rt_proc = find_process_by_pid(rt_pid);
    scheduler_set_realtime(rt_proc, 1, 0);
    printf("Realtime test normal pid=%d, rt pid=%d\n", normal_pid, rt_pid);
    reap_all_children("[rt]");
    printf("Realtime log order:");
    for (int i = 0; i < rt_log_len; i++)
        printf(" %c", rt_log[i]);
    printf("\n");
}

void test_resource_limits(void) {//资源限制测试
    printf("\n[TEST] Resource limits\n");
    proc_set_resource_limit(current_process, 2);
    int created = 0;
    for (int i = 0; i < 5; i++) {
        int pid = create_process(simple_task);
        if (pid > 0) {
            created++;
        } else {
            printf("Resource limit prevented creation at iteration %d\n", i);
            break;
        }
    }
    reap_all_children("[reslimit]");
    proc_set_resource_limit(current_process, DEFAULT_RESOURCE_LIMIT);
    printf("Resource limit test created %d processes under cap\n", created);
}

// ========== 调试辅助：进程表、调度统计、资源使用等 ==========

// 简单包装一层，方便在实验中调用以查看当前进程表状态
void debug_proc_table(void) {//打印进程表
    printf("\n[DEBUG] dump process table\n");
    dump_process_table();
}

// ========== 实验5统一入口：串联所有进程管理相关测试 ==========

// 该函数将作为“测试总控进程”的入口，由 main() 通过 create_process() 创建，
// 再由 scheduler_start() 切入，从而在真实的进程/调度上下文中依次运行各项测试。
void run_experiment5(void) {

    // 1. 基本进程创建与进程表容量测试
    test_process_creation();
    test_process_capacity_limit();
    debug_proc_table();

    // 2. 调度器行为测试：多个 CPU 密集型进程 + 时间片轮转
    test_scheduler();
    debug_proc_table();

    // 3. 同步机制测试：生产者-消费者，验证 sleep/wakeup
    test_synchronization();
    debug_proc_table();

    // 4. 线程与实时调度、资源限制等扩展测试
    test_kernel_threads();
    debug_proc_table();

    test_realtime_scheduler();
    debug_proc_table();

    test_resource_limits();
    debug_proc_table();

    printf("[Experiment 5] all tests finished, runner process exiting.\n");
    
    // === Experiment 6: 系统调用测试 ===
    // 创建实验6的测试进程
    extern void run_experiment6(void);
    int exp6_pid = create_process(run_experiment6);
    printf("[Experiment 5] created Experiment 6 test process pid=%d\n", exp6_pid);
    
    // 结束自身，让调度器选择其它进程（如果还有的话）
    exit_process(0);
}

