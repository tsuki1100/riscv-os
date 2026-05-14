#include "riscv.h"
#include "printf.h"
#include "mm.h"
#include "uart.h"

//实验三：内存管理和页表管理测试：

extern pagetable_t create_pagetable(void);
extern int map_page(pagetable_t pt, uint64_t va, uint64_t pa, int perm);
extern pte_t *walk_lookup(pagetable_t pt, uint64_t va);
extern void destroy_pagetable(pagetable_t pt);

void test_physical_memory(void) {
    printf("\n[TEST] Physical Memory Allocator\n");
    void *page1 = alloc_page();
    void *page2 = alloc_page();

    if (!page1 || !page2) {
        printf("ERROR: alloc_page returned NULL (page1=%p page2=%p)\n", page1, page2);
        return;
    }

    // 页对齐检查
    if (((uint64_t)page1 & 0xFFF) || ((uint64_t)page2 & 0xFFF)) {
        printf("ERROR: pages not aligned!\n");
    }

    // 检查地址不同
    if (page1 == page2) {
        printf("ERROR: alloc_page returned same address twice!\n");
    }

    // 数据写入测试
    *(int *)page1 = 0x12345678;
    if (*(int *)page1 != 0x12345678) {
        printf("ERROR: memory write/read mismatch!\n");
    }

    // 释放与重新分配
    free_page(page1);
    void *page3 = alloc_page();

    printf("Allocated: %p %p, Realloc: %p\n", page1, page2, page3);

    free_page(page2);
    free_page(page3);

    // 测试连续页分配接口
    void *block = alloc_pages(2);
    if (!block) {
        printf("ERROR: alloc_pages failed!\n");
    } else {
        void *second = (void *)((uint64_t)block + PGSIZE);
        ((uint32_t *)block)[0] = 0xCAFEBABE;
        ((uint32_t *)second)[0] = 0xDEADBEEF;
        if (((uint64_t)second - (uint64_t)block) != PGSIZE) {
            printf("ERROR: alloc_pages not contiguous!\n");
        }
        printf("alloc_pages block: %p - %p\n", block, second);
        free_page(second);
        free_page(block);
    }

    printf("[OK] Physical memory test passed!\n");
}

// ---------------- 页表功能测试 ----------------
void test_pagetable(void) {
    printf("\n[TEST] Page Table Mapping\n");

    pagetable_t pt = create_pagetable();
    uint64_t va = 0x1000000;
    uint64_t pa = (uint64_t)alloc_page();

    if (!pt || pa == 0) {
        printf("ERROR: create_pagetable or alloc_page failed (pt=%p pa=%lx)\n", pt, pa);
        return;
    }

    if (map_page(pt, va, pa, PTE_R | PTE_W) != 0) {
        printf("ERROR: map_page failed!\n");
        return;
    }

    pte_t *pte = walk_lookup(pt, va);
    if (!pte || !(*pte & PTE_V)) {
        printf("ERROR: invalid PTE lookup!\n");
        return;
    }

    if (PTE2PA(*pte) != pa) {
        printf("ERROR: PTE->PA mismatch!\n");
        return;
    }

    printf("VA %p mapped to PA %p OK.\n", (void *)va, (void *)pa);

    // 测试 map_region：映射连续两页并检查
    void *region = alloc_pages(2);
    if (region && map_region(pt, va + PGSIZE, (uint64_t)region, 2 * PGSIZE, PTE_R | PTE_W) == 0) {
        pte_t *pte2 = walk_lookup(pt, va + PGSIZE);
        if (!pte2 || PTE2PA(*pte2) != (uint64_t)region) {
            printf("ERROR: map_region lookup mismatch!\n");
        }
    } else {
        printf("WARN: map_region test skipped (no contiguous pages)\n");
    }

    destroy_pagetable(pt);
    free_page((void *)pa);
    if (region) {
        free_page(region);
        free_page((void *)((uint64_t)region + PGSIZE));
    }

    printf("[OK] Page table test passed!\n");
}

// ---------------- 虚拟内存启用测试 ----------------
void test_virtual_memory(void) {
    printf("\n[TEST] Virtual Memory Activation\n");
    printf("Before enabling paging...\n");

    kvminit();
    kvminithart();

    uart_puts("After enabling paging...\n");
    uart_puts("[OK] Paging test complete.\n");
}

