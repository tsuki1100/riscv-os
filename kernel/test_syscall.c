#include "printf.h"
#include "riscv.h"
#include "proc.h"
#include "syscall.h"
#include "string.h"
#include "uart.h"

//实验六，系统调用相关测试：

// 调试标志
static int debug_syscalls = 1;


// 创建一个临时的 trapframe 并调用系统调用分发器
static int invoke_syscall(int num, uint64_t arg0, uint64_t arg1, uint64_t arg2, 
                          uint64_t arg3, uint64_t arg4, uint64_t arg5) {
    struct trapframe tf = {0};
    
    // 设置系统调用号
    tf.a7 = num;
    
    // 设置参数（RISC-V 调用约定：a0-a5）
    tf.a0 = arg0;
    tf.a1 = arg1;
    tf.a2 = arg2;
    tf.a3 = arg3;
    tf.a4 = arg4;
    tf.a5 = arg5;
    
    // 调用系统调用分发器
    syscall_dispatch(&tf);
    // 返回结果（在 a0 中）
    return (int)tf.a0;
}

// 获取时间
static uint64_t get_time(void) {
    return r_time();
}

// ===================== 1.进行基本功能测试 =====================
void test_basic_syscalls(void) {
    printf("\n======基础系统调用测试======\n");
    
    // 测试 getpid
    int pid = invoke_syscall(SYS_GETPID, 0, 0, 0, 0, 0, 0);
    printf("Current PID: %d\n", pid);
    
    // 测试 fork（当前实现返回错误，这是预期的）
    int fork_result = invoke_syscall(SYS_FORK, 0, 0, 0, 0, 0, 0);
    if (fork_result < 0) {
        printf("Fork failed (expected in current implementation)\n");
        int errno = invoke_syscall(SYS_GETERRNO, 0, 0, 0, 0, 0, 0);
        printf("Error code: %d\n", errno);
    } else {
        printf("Fork succeeded, child PID: %d\n", fork_result);
    }
    
    // 测试 write
    char buffer[] = "Hello from syscall test!\n";
    int bytes_written = invoke_syscall(SYS_WRITE, 1, (uint64_t)buffer, strlen(buffer), 0, 0, 0);
    printf("Wrote %d bytes\n", bytes_written);
    
    int errno = invoke_syscall(SYS_GETERRNO, 0, 0, 0, 0, 0, 0);//由于sys_write成功，所以errno为0
    printf("Current errno: %d\n", errno);
    
    printf("======基础测试完成======\n");
}

// ===================== 2.进行参数传递测试 =====================

void test_parameter_passing(void) {
    printf("\n======参数传递测试======\n");
    
    // 测试 write 系统调用的参数传递
    char msg[] = "Hello, World!\n";
    int result = invoke_syscall(SYS_WRITE, 1, (uint64_t)msg, strlen(msg), 0, 0, 0);//返回实际写入的字节数
    printf("Wrote %d bytes to fd=1\n", result);
    
    // 测试无效的文件描述符
    printf("Testing invalid file descriptor...\n");
    result = invoke_syscall(SYS_WRITE, 999, (uint64_t)msg, strlen(msg), 0, 0, 0);
    printf("Write to invalid fd result: %d (expected -1)\n", result);
    int errno = invoke_syscall(SYS_GETERRNO, 0, 0, 0, 0, 0, 0);
    printf("Error code: %d\n", errno);
    
    // 测试负数长度（期望：被拒绝，返回-1）
    printf("Testing negative length...\n");
    result = invoke_syscall(SYS_WRITE, 1, (uint64_t)msg, -1, 0, 0, 0);
    printf("Write with negative length result: %d (expected -1)\n", result);
    errno = invoke_syscall(SYS_GETERRNO, 0, 0, 0, 0, 0, 0);
    printf("Error code: %d\n", errno);
    
    // 测试 open 系统调用
    printf("Testing open system call...\n");
    char path[] = "/dev/stdout";
    int flags = 0;  // O_RDONLY (简化实现中暂不使用)
    int mode = 0;
    int open_fd = invoke_syscall(SYS_OPEN, (uint64_t)path, flags, mode, 0, 0, 0);
    printf("Open %s returned fd: %d\n", path, open_fd);
    
    if (open_fd >= 0) {
        // 测试 close
        result = invoke_syscall(SYS_CLOSE, open_fd, 0, 0, 0, 0, 0);
        printf("Close fd=%d result: %d\n", open_fd, result);
    }
    
    // 测试 sbrk
    printf("Testing sbrk system call...\n");
    int old_brk = invoke_syscall(SYS_SBRK, 4096, 0, 0, 0, 0, 0);  // 增长 4KB
    printf("sbrk(4096) returned: %d\n", old_brk);
    
    int new_brk = invoke_syscall(SYS_SBRK, 0, 0, 0, 0, 0, 0);  // 获取当前 brk
    printf("sbrk(0) returned: %d\n", new_brk);
    
    printf("======参数传递测试完成======\n");
}


// ===================== 3.安全性测试 =====================

void test_security(void) {
    printf("\n======测试安全性======\n");
    
    // 测试无效指针访问
    printf("Testing invalid pointer access...\n");
    char *invalid_ptr = (char*)0x1000000;  //用户态的虚拟地址
    int result = invoke_syscall(SYS_WRITE, 1, (uint64_t)invalid_ptr, 10, 0, 0, 0);
    printf("Invalid pointer write result: %d (expected -1)\n", result);
    int errno = invoke_syscall(SYS_GETERRNO, 0, 0, 0, 0, 0, 0);
    printf("Error code: %d\n", errno);
    
    // 测试空指针
    printf("Testing NULL pointer...\n");
    result = invoke_syscall(SYS_WRITE, 1, 0, 10, 0, 0, 0);
    printf("NULL pointer write result: %d (expected -1)\n", result);
    errno = invoke_syscall(SYS_GETERRNO, 0, 0, 0, 0, 0, 0);
    printf("Error code: %d\n", errno);
    
    // 测试缓冲区边界（尝试读取超过 MAXARG 限制）
    printf("Testing buffer boundary...\n");
    char small_buf[4];
    // 注意：read 当前实现会阻塞等待输入，所以这里只测试超过 MAXARG 的情况
    // 测试 count 超过 MAXARG (1024) 的情况，应该返回错误
    result = invoke_syscall(SYS_READ, 0, (uint64_t)small_buf, MAXARG + 1, 0, 0, 0);
    printf("Read with count > MAXARG result: %d (expected -1)\n", result);
    errno = invoke_syscall(SYS_GETERRNO, 0, 0, 0, 0, 0, 0);
    printf("Error code: %d\n", errno);
    
    // 注意：不测试 count 小于缓冲区大小的情况，因为 read() 会阻塞等待输入
    // 实际的缓冲区溢出检查应该在用户程序中完成，或者通过页表权限检查
    
    // 测试权限检查（kill 其他进程）
    printf("Testing permission check (kill other process)...\n");
    int other_pid = 999;  // 不存在的进程
    result = invoke_syscall(SYS_KILL, other_pid, 0, 0, 0, 0, 0);
    printf("Kill non-existent process result: %d (expected -1)\n", result);
    errno = invoke_syscall(SYS_GETERRNO, 0, 0, 0, 0, 0, 0);
    printf("Error code: %d\n", errno);
    
    // 测试无效系统调用号
    printf("Testing invalid syscall number...\n");
    struct trapframe tf = {0};
    tf.a7 = 999;  // 无效的系统调用号
    syscall_dispatch(&tf);
    result = (int)tf.a0;
    printf("Invalid syscall result: %d (expected -1)\n", result);
    errno = invoke_syscall(SYS_GETERRNO, 0, 0, 0, 0, 0, 0);
    printf("Error code: %d\n", errno);
    
    printf("======安全性测试结束======\n");
}

// ===================== 4.性能测试 =====================

void test_syscall_performance(void) {
    printf("\n======性能测试======\n");
    
    uint64_t start_time = get_time();
    
    //进行大量系统调用测试：
    const int iterations = 1000;  
    for (int i = 0; i < iterations; i++) {
        invoke_syscall(SYS_GETPID, 0, 0, 0, 0, 0, 0);  // 简单的系统调用
    }
    
    uint64_t end_time = get_time();
    uint64_t elapsed = end_time - start_time;
    
    printf("%d getpid() calls took %lu cycles\n", iterations, (unsigned long)elapsed);
    printf("Average: %lu cycles per call\n", (unsigned long)(elapsed / iterations));
    
    // 测试 write 系统调用的性能
    char buffer[] = "a";
    start_time = get_time();
    for (int i = 0; i < 1000; i++) {
        invoke_syscall(SYS_WRITE, 1, (uint64_t)buffer, 4, 0, 0, 0);
    }
    end_time = get_time();
    elapsed = end_time - start_time;
    printf("\n1000 write() calls took %lu cycles\n", (unsigned long)elapsed);
    printf("Average: %lu cycles per write call\n", (unsigned long)(elapsed / 1000));
    
    printf("======性能测试完成======\n");
}

// ===================== 系统调用跟踪调试 =====================
// 在系统调用分发器中添加调试信息
void test_syscall_tracing(void) {
    printf("\n======系统调用追踪======\n");
    
    if (debug_syscalls) {
        printf("Debug mode enabled\n");
        
        // 测试几个系统调用，观察调试输出
        printf("Calling getpid...\n");
        int pid = invoke_syscall(SYS_GETPID, 0, 0, 0, 0, 0, 0);
        printf("getpid returned: %d\n", pid);
        
        printf("Calling write...\n");
        char msg[] = "Tracing test\n";
        int bytes = invoke_syscall(SYS_WRITE, 1, (uint64_t)msg, strlen(msg), 0, 0, 0);
        printf("write returned: %d\n", bytes);
        
        printf("Calling geterrno...\n");
        int errno = invoke_syscall(SYS_GETERRNO, 0, 0, 0, 0, 0, 0);
        printf("geterrno returned: %d\n", errno);
    }
    
    printf("======系统调用追踪测试完成======\n");
}

// ===================== 实验6主测试函数 =====================

void run_experiment6(void) {
    printf("//////////实验六相关测试//////////\n");
    
    // 确保当前有进程在运行
    struct proc *p = current_process;
    if (p == 0) {
        printf("ERROR: No current process! Cannot test system calls.\n");
        return;
    }
    
    printf("Current process: PID=%d\n", p->pid);
    
    // 运行各项测试
    test_basic_syscalls();
    test_parameter_passing();
    test_security();
    test_syscall_performance();
    test_syscall_tracing();
    
    printf("\n======实验六测试完成======\n");
}
