#include "elf.h"
#include "../include/elf.h"  // 包含 ELF 结构体定义
#include "riscv.h"
#include "mm.h"
#include "printf.h"
#include "string.h"

//文件加载器实现
// 简单的文件读取接口（当前从内存读取，未来可以扩展为从文件系统读取）
// 由于当前没有文件系统，我们通过 sys_read 系统调用来读取文件
// 这个函数尝试从文件描述符读取 ELF 文件内容
// 注意：当前未使用，保留用于未来扩展
__attribute__((unused)) static int read_elf_from_fd(int fd, void *buf, uint64_t offset, uint64_t size) {
    // TODO: 实现真正的文件系统读取
    // 当前简化实现：假设可以通过 sys_read 读取文件
    // 但 sys_read 当前只支持标准输入，所以这里暂时返回错误
    
    (void)fd;
    (void)buf;
    (void)offset;
    (void)size;
    
    return -1;  // 暂不支持从文件系统读取
}

// 验证 ELF 文件头
static int is_elf(const struct elfhdr *hdr) {
    if (hdr->e_magic != ELF_MAGIC) {
        return 0;
    }
    if (hdr->e_class != 2) {  // 必须是 64 位
        return 0;
    }
    if (hdr->e_machine != EM_RISCV) {  // 必须是 RISC-V
        return 0;
    }
    if (hdr->e_type != ET_EXEC && hdr->e_type != ET_DYN) {  // 必须是可执行文件或动态库
        return 0;
    }
    return 1;
}

// 从内存加载 ELF 文件
// elf_data: ELF 文件在内存中的起始地址
// elf_size: ELF 文件大小
// pagetable: 目标页表
// entry: 返回程序入口地址
int load_elf_from_memory(const void *elf_data, uint64_t elf_size,
                         pagetable_t pagetable, uint64_t *entry) {
    if (elf_data == 0 || pagetable == 0 || entry == 0) {
        return -1;
    }
    
    // 读取 ELF 文件头
    if (elf_size < sizeof(struct elfhdr)) {
        printf("ELF: File too small\n");
        return -1;
    }
    
    const struct elfhdr *hdr = (const struct elfhdr *)elf_data;
    
    // 验证 ELF 文件
    if (!is_elf(hdr)) {
        printf("ELF: Invalid ELF file\n");
        return -1;
    }
    
    // 检查程序头表
    if (hdr->e_phoff == 0 || hdr->e_phnum == 0) {
        printf("ELF: No program headers\n");
        return -1;
    }
    
    if (hdr->e_phoff + hdr->e_phnum * hdr->e_phentsize > elf_size) {
        printf("ELF: Program header table out of bounds\n");
        return -1;
    }
    
    // 保存入口地址
    *entry = hdr->e_entry;
    
    // 遍历程序头表，加载所有 PT_LOAD 段
    const struct proghdr *ph = (const struct proghdr *)((const char *)elf_data + hdr->e_phoff);
    
    for (int i = 0; i < hdr->e_phnum; i++, ph++) {
        if (ph->p_type != PT_LOAD) {
            continue;  // 只加载 PT_LOAD 段
        }
        
        // 检查段是否在文件范围内
        if (ph->p_offset + ph->p_filesz > elf_size) {
            printf("ELF: Segment %d out of bounds\n", i);
            return -1;
        }
        
        // 计算需要映射的页数
        uint64_t va_start = PGROUNDDOWN(ph->p_va);
        uint64_t va_end = PGROUNDUP(ph->p_va + ph->p_memsz);
        uint64_t num_pages = (va_end - va_start) / PGSIZE;
        
        if (num_pages == 0) {
            continue;  // 空段，跳过
        }
        
        // 分配物理页并映射
        for (uint64_t j = 0; j < num_pages; j++) {
            uint64_t va = va_start + j * PGSIZE;
            void *page = alloc_page();
            if (page == 0) {
                printf("ELF: Failed to allocate page for segment %d\n", i);
                return -1;
            }
            
            // 初始化页面（清零）
            memset(page, 0, PGSIZE);
            
            // 如果这个页面在文件数据范围内，复制数据
            if (va < ph->p_va + ph->p_filesz) {
                // 计算这个页面在段中的偏移
                uint64_t seg_offset = va - ph->p_va;
                if (seg_offset < ph->p_filesz) {
                    uint64_t file_offset = ph->p_offset + seg_offset;
                    uint64_t copy_size = PGSIZE;
                    
                    // 确保不超过文件大小
                    if (file_offset + copy_size > ph->p_offset + ph->p_filesz) {
                        copy_size = (ph->p_offset + ph->p_filesz) - file_offset;
                    }
                    
                    // 确保不超过段边界
                    if (va + copy_size > ph->p_va + ph->p_memsz) {
                        copy_size = (ph->p_va + ph->p_memsz) - va;
                    }
                    
                    // 复制数据（从文件到页面）
                    if (file_offset < elf_size && file_offset + copy_size <= elf_size) {
                        memmove(page, (const char *)elf_data + file_offset, copy_size);
                    }
                }
            }
            
            // 确定页权限
            int perm = PTE_U;  // 用户页
            if (ph->p_flags & PF_R) {
                perm |= PTE_R;
            }
            if (ph->p_flags & PF_W) {
                perm |= PTE_W;
            }
            if (ph->p_flags & PF_X) {
                perm |= PTE_X;
            }
            
            // 映射到页表
            if (map_page(pagetable, va, KVA2PA(page), perm) < 0) {
                free_page(page);
                printf("ELF: Failed to map page for segment %d\n", i);
                return -1;
            }
        }
    }
    
    return 0;  // 成功
}

// 从文件路径加载 ELF 文件（需要文件系统支持）
// 当前实现：尝试通过 sys_read 读取文件，但需要先打开文件
// 由于当前文件系统支持有限，这个函数暂时返回错误
int load_elf_file(const char *path, pagetable_t pagetable, uint64_t *entry) {
    // TODO: 实现真正的文件系统读取
    // 步骤：
    // 1. 打开文件（sys_open）
    // 2. 读取 ELF 文件头
    // 3. 读取所有程序段
    // 4. 调用 load_elf_from_memory 加载
    
    (void)path;
    (void)pagetable;
    (void)entry;
    
    printf("ELF: File system not yet implemented, cannot load from path\n");
    return -1;  // 暂不支持从文件系统读取
}

