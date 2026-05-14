//用户态程序入口点，用户程序加载时执行 ，处于U模式
    .section .text
    .globl _start
    .align 2

_start:
    
    li sp, 0x80000000    // 设置栈指针（用户栈在0x80000000附近）
    call main            // 调用test_syscall.c中main函数
    li a0, 0             // 如果 main 返回，调用 exit(0)
    call exit

    j .                  // exit 不应该返回，但以防万一

