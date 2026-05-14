#include "console.h"
#include <stdint.h>
#include "uart.h"
#include "printf.h"
#include "mm.h"
#include "riscv.h"
#include "trap.h"
#include "proc.h"
#include "fs.h"
#include "syscall.h"
#include "proc.h"
// 添加文件系统初始化函数的声明

extern void binit(void);
extern void iinit(void);
extern void fileinit(void);
extern void fsinit(int dev);

extern char end[];
extern void test_physical_memory(void);
extern void test_pagetable(void);
extern void test_virtual_memory(void);
extern void test_timer_interrupt(void);
extern void test_exception_handling(void);
extern void test_interrupt_overhead(void);
extern void test_process_creation(void);
extern void test_scheduler(void);
extern void test_synchronization(void);
extern void test_priority_scheduler(void);
extern void run_experiment5(void);
extern void run_experiment6(void);
extern void test_file_system(void);

// 创建一个专门的测试进程函数
void run_file_system_test(void) {
    printf("=== 文件系统测试进程启动 ===\n");
    printf("PID: %d\n", current_process ? current_process->pid : -1);
    
    // 运行测试
    test_file_system();
    
    printf("=== 文件系统测试进程结束 ===\n");
    
    // 测试完成后退出
    printf("All tests completed, exiting test process...\n");
    
    // 使用系统调用退出
    exit_process(0);
    
    // 如果 exit 失败，循环等待
    while (1) {
        asm volatile("wfi");
    }
}

void main(void) {
    clear_screen();
    uart_init();

    trap_init();
    console_init();

    uint64_t free_start = PGROUNDUP((uint64_t)end);
    pmm_init(free_start, PHYSTOP);
    kvminit();
    kvminithart();

    printf("Initializing file system...\n");
    binit();
    iinit();
    fileinit();
    fsinit(1);
    printf("File system initialized successfully\n");

    // 初始化进程子系统
    proc_init();
    
    // 创建文件系统测试进程
    printf("Creating file system test process...\n");
    struct proc *test_proc = alloc_process();
    if (test_proc) {
        test_proc->entry = run_file_system_test;
        strcpy(test_proc->name, "fs_test");
        test_proc->state = PROC_RUNNABLE;
        test_proc->is_kernel_thread = 1;
        
        current_process = test_proc;
        printf("File system test process created: PID=%d, name=%s\n", 
               test_proc->pid, test_proc->name);
    } else {
        printf("ERROR: Failed to create test process!\n");
        for (;;) asm volatile("wfi");
    }
    
    // 文件系统测试
    printf("Directly running file system tests...\n");
    test_file_system();
    
    printf("File system tests completed.\n");
    
    // 运行优先级调度测试
    printf("\nRunning priority scheduler tests...\n");
    test_priority_scheduler();
    
    printf("Priority scheduler tests completed.\n");
    
    // 完成后停止
    for (;;) {
        asm volatile("wfi");
    }
}





