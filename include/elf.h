
#ifndef ELF_H
#define ELF_H

#include <stdint.h>
//可执行文件说明书，加载程序到内存
// ELF 魔数
#define ELF_MAGIC 0x464C457FU  // "\x7FELF"

// ELF 文件类型
#define ET_NONE   0  // 无文件类型
#define ET_REL    1  // 可重定位文件
#define ET_EXEC   2  // 可执行文件
#define ET_DYN    3  // 共享目标文件
#define ET_CORE   4  // 核心文件

// ELF 机器类型
#define EM_RISCV  243  // RISC-V

// 程序头类型
#define PT_NULL    0  // 未使用
#define PT_LOAD    1  // 可加载段
#define PT_DYNAMIC 2  // 动态链接信息
#define PT_INTERP  3  // 解释器路径
#define PT_NOTE    4  // 注释信息
#define PT_SHLIB   5  // 共享库
#define PT_PHDR    6  // 程序头表

// 段标志
#define PF_X 0x1  // 可执行
#define PF_W 0x2  // 可写
#define PF_R 0x4  // 可读

// ELF 文件头（64位）
struct elfhdr {
    uint32_t e_magic;      // ELF 魔数
    uint8_t  e_class;      // 文件类别（1=32位, 2=64位）
    uint8_t  e_data;       // 数据编码（1=小端, 2=大端）
    uint8_t  e_version;    // ELF 版本
    uint8_t  e_osabi;      // 操作系统 ABI
    uint8_t  e_abiversion; // ABI 版本
    uint8_t  e_pad[7];     // 填充
    uint16_t e_type;       // 文件类型
    uint16_t e_machine;    // 机器类型
    uint32_t e_version2;   // ELF 版本（再次）
    uint64_t e_entry;      // 程序入口地址
    uint64_t e_phoff;      // 程序头表偏移
    uint64_t e_shoff;      // 节头表偏移
    uint32_t e_flags;      // 处理器特定标志
    uint16_t e_ehsize;     // ELF 头大小
    uint16_t e_phentsize;  // 程序头表项大小
    uint16_t e_phnum;      // 程序头表项数量
    uint16_t e_shentsize;  // 节头表项大小
    uint16_t e_shnum;      // 节头表项数量
    uint16_t e_shstrndx;   // 节名字符串表索引
};

// 程序头（64位）
struct proghdr {
    uint32_t p_type;   // 段类型
    uint32_t p_flags;  // 段标志
    uint64_t p_offset; // 段在文件中的偏移
    uint64_t p_va;     // 段的虚拟地址
    uint64_t p_pa;     // 段的物理地址（通常等于虚拟地址）
    uint64_t p_filesz; // 段在文件中的大小
    uint64_t p_memsz;  // 段在内存中的大小
    uint64_t p_align;  // 段对齐
};

#endif // ELF_H

