#include "user.h"
//main函数入口地址：
//这里实际上并没有执行，或者说并没有进行用户态和内核态的切换，好吧，确实没实现
int main(void) {
    // 测试 getpid
    int pid = getpid();
    (void)pid;  // 抑制未使用变量警告
    write(1, "getpid: ", 8);
    // 简化：直接输出，不格式化
    
    // 测试 write
    const char *msg = "Hello from user space!\n";
    int n = write(1, msg, strlen(msg));
    if (n < 0) {
        const char *err = strerror(errno);
        write(1, "write failed: ", 14);
        write(1, err, strlen(err));
        write(1, "\n", 1);
        exit(1);
    }
    
    // 测试 errno
    int err = geterrno();
    (void)err;  // 抑制未使用变量警告
    write(1, "errno: ", 7);
    // 简化：直接输出，不格式化
    
    exit(0);
}

