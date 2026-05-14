#include "printf.h"
#include "syscall.h"
#include "proc.h"
#include "mm.h"
#include "elf.h"
#include "string.h"

// 声明外部 ELF 文件（需要链接时嵌入）
// 注意：这是一个示例，实际使用时需要将 ELF 文件嵌入到内核中
// 或者通过其他方式获取 ELF 文件内容

// 测试用户态程序执行
void test_user_program_execution(void) {
    printf("\n[TEST] User program execution test\n");
    
    // 方法1：尝试从文件系统加载（当前不支持）
    printf("Attempting to load user program from memory...\n");
    
    // 方法2：如果 ELF 文件已经在内存中（例如通过 objcopy 嵌入）
    // 这里提供一个框架，实际使用时需要：
    // 1. 将 user/hello.elf 转换为 C 数组并链接到内核
    // 2. 或者通过其他方式将 ELF 文件加载到内存
    
    // 示例代码（当 ELF 在内存中时）：
    /*
    extern const unsigned char hello_elf[];
    extern const unsigned int hello_elf_size;
    
    // 分配内存存储 ELF（如果需要复制）
    void *elf_buf = alloc_pages((hello_elf_size + PGSIZE - 1) / PGSIZE);
    memcpy(elf_buf, hello_elf, hello_elf_size);
    
    // 调用 exec 系统调用
    struct trapframe tf = {0};
    tf.a7 = SYS_EXEC;
    tf.a0 = (uint64_t)"hello";  // 路径名
    tf.a1 = (uint64_t)elf_buf;  // ELF 数据地址
    tf.a2 = hello_elf_size;     // ELF 大小
    
    printf("Calling exec to load user program...\n");
    syscall_dispatch(&tf);
    // exec 成功会跳转到用户态，不会返回
    */
    
    printf("Note: To test user program execution:\n");
    printf("1. Embed user/hello.elf into kernel (convert to C array)\n");
    printf("2. Or implement file system to load ELF files\n");
    printf("3. Then call exec(\"hello\", elf_data, elf_size)\n");
    
    printf("[TEST] User program execution test completed\n");
}

