#ifndef KERNEL_ELF_H
#define KERNEL_ELF_H

#include <stdint.h>
#include "riscv.h"

// 从内存加载 ELF 文件
// elf_data: ELF 文件在内存中的起始地址
// elf_size: ELF 文件大小
// pagetable: 目标页表
// entry: 返回程序入口地址
int load_elf_from_memory(const void *elf_data, uint64_t elf_size,
                         pagetable_t pagetable, uint64_t *entry);

// 从文件路径加载 ELF 文件（需要文件系统支持）
int load_elf_file(const char *path, pagetable_t pagetable, uint64_t *entry);

#endif // KERNEL_ELF_H

