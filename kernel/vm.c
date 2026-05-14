#include "riscv.h"
#include "printf.h"
#include "uart.h"
#include "mm.h"

pagetable_t kernel_pagetable;//内核页表根

// 页表遍历：找到页表项
pte_t *walk(pagetable_t pagetable, uint64_t va, int alloc) {
    if (va >= MAXVA)//虚地址范围检查
        return 0;

    for (int level = 2; level > 0; level--) {//从第2级页表开始，逐级查找
        pte_t *pte = &pagetable[PX(level, va)];
        if (*pte & PTE_V) {//如果页表项有效，则继续查找下一级页表
            pagetable = (pagetable_t)PA2KVA(PTE2PA(*pte));
        } else {//如果页表项无效，则分配新页表
            if (!alloc)//alloc=0,查找模式
                return 0;
	    //alloc=1,查找或创作模式
            pagetable_t newpage = (pagetable_t)alloc_page();//分配新页表
            if (newpage == 0)//如果分配失败，则返回0    
                return 0;
            memset(newpage, 0, PGSIZE);//初始化新页表
            *pte = PA2PTE(KVA2PA(newpage)) | PTE_V;
            pagetable = newpage;
        }   //如果页表项有效，则继续查找下一级页表
    }
    return &pagetable[PX(0, va)];//返回最后一级页表项的地址
}

// walk_create：必要时创建中间页表
pte_t *walk_create(pagetable_t pagetable, uint64_t va) {
    return walk(pagetable, va, 1);
}

// 查找虚拟地址对应的PTE，不分配新页表
pte_t *walk_lookup(pagetable_t pagetable, uint64_t va) {
    return walk(pagetable, va, 0);
}

// 创建新页表
pagetable_t create_pagetable(void) {
    pagetable_t pagetable = (pagetable_t)alloc_page();
    if (pagetable == 0)//如果分配失败，则返回0
        return 0;
    memset(pagetable, 0, PGSIZE);
    return pagetable;
}

// 建立虚拟地址到物理地址映射（单页）
int map_page(pagetable_t pt, uint64_t va, uint64_t pa, int perm) {
    if ((va % PGSIZE) || (pa % PGSIZE))//页对齐检查
        return -1;
    pte_t *pte = walk(pt, va, 1);
    if (pte == 0)//如果页表项无效，则返回-1
        return -1;
    if (*pte & PTE_V)//如果页表项有效，则返回-1
        return -1; 
    *pte = PA2PTE(pa) | perm | PTE_V;//设置页表项
    return 0;
}

// 按区间建立映射
int map_region(pagetable_t pt, uint64_t va, uint64_t pa, uint64_t sz, int perm) {
    if (sz == 0)
        return 0;
    if ((va % PGSIZE) || (pa % PGSIZE))
        return -1;
    uint64_t length = PGROUNDUP(sz);
    uint64_t mapped = 0;
    while (mapped < length) {
        if (map_page(pt, va + mapped, pa + mapped, perm) < 0) {
            // 失败则回滚已经建立的映射，确保状态一致
            if (mapped)
                unmap_pages(pt, va, mapped, 0);
            return -1;
        }
        mapped += PGSIZE;
    }
    return 0;
}

// 销毁页表，递归释放所有页表页
void destroy_pagetable(pagetable_t pt) {
    for (int i = 0; i < 512; i++) {
        pte_t pte = pt[i];
        if (pte & PTE_V) {
            // 判断是否是中间页表（没有R/W/X权限）
            if ((pte & (PTE_R | PTE_W | PTE_X)) == 0) {
                uint64_t child = PTE2PA(pte);
                destroy_pagetable((pagetable_t)PA2KVA(child));
            }
            pt[i] = 0;
        }
    }
    free_page(pt);
}

// 销毁页表，且释放叶子物理页,用于销毁用户页表并归还物理页
void destroy_pagetable_full(pagetable_t pt) {
    if (pt == 0)
        return;
    
    // 处理所有有效的 PTE
    for (int i = 0; i < 512; i++) {
        pte_t pte = pt[i];
        if (pte & PTE_V) {
            if ((pte & (PTE_R | PTE_W | PTE_X)) == 0) {
                // 中间页表：先保存物理地址，清除 PTE，然后递归销毁
                uint64_t child = PTE2PA(pte);
                pt[i] = 0;  // 先清除 PTE，避免在递归销毁后访问无效的 PTE
                destroy_pagetable_full((pagetable_t)PA2KVA(child));
            } else {
                // 叶子页：释放物理页
                uint64_t leaf_pa = PTE2PA(pte);
                uint64_t leaf_va = (uint64_t)PA2KVA(leaf_pa);
                // 检查是否是内核共享页或 MMIO 页（不应该释放）
                // 内核地址空间：0x80000000 - PHYSTOP
                // MMIO 地址：0x10000000
                if (leaf_va < 0x80000000UL || leaf_va >= (uint64_t)PHYSTOP) {
                    if (leaf_pa != 0x10000000UL) {
                        free_page((void *)leaf_va);
                    }
                }
                pt[i] = 0;  // 清除 PTE
            }
        }
    }
    
    // 最后释放页表页本身
    free_page(pt);
}

// 打印页表（调试）
void dump_pagetable(pagetable_t pt, int level) {
    for (int i = 0; i < 512; i++) {
        pte_t pte = pt[i];
        if (pte & PTE_V) {
            uint64_t pa = PTE2PA(pte);
            printf("Level %d Index %d -> PA %p Flags 0x%x\n", level, i, (void *)pa, (int)PTE_FLAGS(pte));
            if ((pte & (PTE_R | PTE_W | PTE_X)) == 0)
                dump_pagetable((pagetable_t)PA2KVA(pa), level + 1);
        }
    }
}

// 取消映射一段页，可选择是否释放叶子物理页
int unmap_pages(pagetable_t pt, uint64_t va, uint64_t sz, int do_free) {
    if (sz == 0)
        return -1;
    if (va % PGSIZE)
        return -1;
    uint64_t length = PGROUNDUP(sz);
    for (uint64_t off = 0; off < length; off += PGSIZE) {
        uint64_t a = va + off;
        pte_t *pte = walk(pt, a, 0);
        if (pte == 0 || (*pte & PTE_V) == 0)
            return -1;
        if (do_free && ((*pte & (PTE_R | PTE_W | PTE_X)) != 0)) {
            uint64_t pa = PTE2PA(*pte);
            free_page((void *)PA2KVA(pa));
        }
        *pte = 0;
    }
    return 0;
}

// 将用户/内核虚拟地址翻译为物理地址（若无映射返回0）
uint64_t walkaddr(pagetable_t pt, uint64_t va) {
    pte_t *pte = walk(pt, va, 0);
    if (pte == 0)
        return 0;
    if ((*pte & PTE_V) == 0)
        return 0;
    if ((*pte & (PTE_R | PTE_W | PTE_X)) == 0)
        return 0;
    uint64_t pa = PTE2PA(*pte);
    return pa | (va & (PGSIZE - 1));
}

// 内核映射助手：映射内核虚拟地址到相同物理地址或指定物理地址
static inline int kvmmap(pagetable_t pt, uint64_t va, uint64_t pa, uint64_t sz, int perm) {
    return map_region(pt, va, pa, sz, perm);
}

// 初始化内核页表
void kvminit(void) {
    extern char etext[];//内核代码段的结束地址
    kernel_pagetable = create_pagetable();

    uint64_t ktext_start = 0x80000000UL;
    uint64_t ktext_end = (uint64_t)etext;
    //.text段映射为可读可执行
    if (kvmmap(kernel_pagetable, ktext_start, ktext_start, ktext_end - ktext_start, PTE_R | PTE_X) < 0)
        uart_puts("kvminit: map .text failed\n");

    uint64_t krw_start = PGROUNDUP((uint64_t)etext);//.data+bss+free段映射为可读可写
    if (PHYSTOP > krw_start) {
        if (kvmmap(kernel_pagetable, krw_start, krw_start, PHYSTOP - krw_start, PTE_R | PTE_W) < 0)
            uart_puts("kvminit: map .data+bss+free failed\n");
    }

    // UART MMIO映射为可读可写
    kvmmap(kernel_pagetable, 0x10000000UL, 0x10000000UL, PGSIZE, PTE_R | PTE_W);
    
    printf("kvminit: kernel pagetable created\n");
    // dump_pagetable(kernel_pagetable, 0);
}

// 启用分页,将内核页表加载到satp寄存器
void kvminithart(void) {
    uint64_t satp = MAKE_SATP(kernel_pagetable);
    w_satp(satp);
    sfence_vma();
    uart_puts("kvminithart: paging enabled\n");
}

// 复制页表：递归复制父进程的页表到子进程（写时复制）
// 只复制页表结构，物理页共享（COW - Copy On Write）
static int copy_pagetable_recursive(pagetable_t old, pagetable_t new, int level) {
    for (int i = 0; i < 512; i++) {
        pte_t pte = old[i];
        if (pte & PTE_V) {
            uint64_t pa = PTE2PA(pte);
            uint64_t flags = PTE_FLAGS(pte);
            
            // 如果是中间页表（没有 R/W/X 权限），递归复制
            if ((flags & (PTE_R | PTE_W | PTE_X)) == 0) {
                pagetable_t child_old = (pagetable_t)PA2KVA(pa);
                pagetable_t child_new = create_pagetable();
                if (child_new == 0)
                    return -1;
                
                if (copy_pagetable_recursive(child_old, child_new, level + 1) < 0) {
                    destroy_pagetable(child_new);
                    return -1;
                }
                
                new[i] = PA2PTE(KVA2PA(child_new)) | (flags & ~PTE_V) | PTE_V;
            } else {
                // 叶子页：如果是用户页，需要复制物理页；内核页直接共享
                if (flags & PTE_U) {
                    // 用户页：分配新物理页并复制内容
                    void *new_page = alloc_page();
                    if (new_page == 0)
                        return -1;
                    
                    // 复制页内容
                    memmove(new_page, (void *)PA2KVA(pa), PGSIZE);
                    
                    // 映射到新页表
                    new[i] = PA2PTE(KVA2PA(new_page)) | flags;
                } else {
                    // 内核页：直接共享（内核地址空间在所有进程间共享）
                    new[i] = pte;
                }
            }
        }
    }
    return 0;
}

// 复制页表（用于 fork）
pagetable_t copy_pagetable(pagetable_t old) {
    if (old == 0)
        return 0;
    
    pagetable_t new = create_pagetable();
    if (new == 0)
        return 0;
    
    if (copy_pagetable_recursive(old, new, 0) < 0) {
        destroy_pagetable_full(new);
        return 0;
    }
    
    return new;
}

// 设置用户态地址空间：映射用户栈和代码段
// entry: 程序入口地址（虚拟地址）
// stack_top: 用户栈顶部（虚拟地址）
int setup_user_pagetable(pagetable_t pagetable, uint64_t entry, uint64_t stack_top) {
    if (pagetable == 0) {
        printf("setup_user_pagetable: Invalid pagetable\n");
        return -1;
    }
    
    // 映射用户栈（可读写）
    printf("setup_user_pagetable: Allocating stack page\n");
    void *stack_page = alloc_page();
    if (stack_page == 0) {
        printf("setup_user_pagetable: Failed to allocate stack page\n");
        return -1;
    }
    memset(stack_page, 0, PGSIZE);
    
    printf("setup_user_pagetable: Mapping stack at va=0x%lx, pa=0x%lx\n", 
           stack_top - PGSIZE, KVA2PA(stack_page));
    if (map_page(pagetable, stack_top - PGSIZE, KVA2PA(stack_page), 
                 PTE_R | PTE_W | PTE_U) < 0) {
        printf("setup_user_pagetable: Failed to map stack page\n");
        free_page(stack_page);
        return -1;
    }
    printf("setup_user_pagetable: Stack page mapped successfully\n");
    
    // 映射代码段（可读可执行）
    // 简化实现：假设代码在 entry 地址，分配一页
    printf("setup_user_pagetable: Allocating code page\n");
    void *code_page = alloc_page();
    if (code_page == 0) {
        printf("setup_user_pagetable: Failed to allocate code page\n");
        return -1;
    }
    
    printf("setup_user_pagetable: Mapping code at va=0x%lx, pa=0x%lx\n", 
           entry, KVA2PA(code_page));
    if (map_page(pagetable, entry, KVA2PA(code_page), 
                 PTE_R | PTE_X | PTE_U) < 0) {
        printf("setup_user_pagetable: Failed to map code page\n");
        free_page(code_page);
        return -1;
    }
    printf("setup_user_pagetable: Code page mapped successfully\n");
    
    // 映射内核地址空间（所有进程共享）
    extern pagetable_t kernel_pagetable;
    extern char etext[];
    
    // 映射内核代码段
    uint64_t ktext_start = 0x80000000UL;
    uint64_t ktext_end = (uint64_t)etext;
    printf("setup_user_pagetable: Mapping kernel text region from 0x%lx to 0x%lx\n", 
           ktext_start, ktext_end);
    if (map_region(pagetable, ktext_start, ktext_start, 
                   ktext_end - ktext_start, PTE_R | PTE_X) < 0) {
        printf("setup_user_pagetable: Failed to map kernel text region\n");
        return -1;
    }
    printf("setup_user_pagetable: Kernel text region mapped successfully\n");
    
    // 映射内核数据段
    uint64_t krw_start = PGROUNDUP((uint64_t)etext);
    if (PHYSTOP > krw_start) {
        printf("setup_user_pagetable: Mapping kernel data region from 0x%lx to 0x%lx\n", 
               krw_start, PHYSTOP);
        if (map_region(pagetable, krw_start, krw_start, 
                       PHYSTOP - krw_start, PTE_R | PTE_W) < 0) {
            printf("setup_user_pagetable: Failed to map kernel data region\n");
            return -1;
        }
        printf("setup_user_pagetable: Kernel data region mapped successfully\n");
    }
    
    // 映射 UART MMIO
    printf("setup_user_pagetable: Mapping UART MMIO at 0x10000000\n");
    if (map_page(pagetable, 0x10000000UL, 0x10000000UL, 
                 PTE_R | PTE_W) < 0) {
        printf("setup_user_pagetable: Failed to map UART MMIO\n");
        return -1;
    }
    printf("setup_user_pagetable: UART MMIO mapped successfully\n");
    
    printf("setup_user_pagetable: All mappings completed successfully\n");
    return 0;
}

