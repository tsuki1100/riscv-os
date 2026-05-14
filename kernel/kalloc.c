#include "riscv.h"
#include "printf.h"
#include "mm.h"

//物理内存分配
struct run {
    struct run *next;
};

static struct run *freelist;  // 空闲页链表头
static uint64_t managed_start;//管理物理内存的起始地址
static uint64_t managed_end;//管理物理内存的结束地址

// 初始化物理内存分配器，限定管理区间
void pmm_init(uint64_t start, uint64_t end) {
    managed_start = PGROUNDUP(start);
    managed_end = PGROUNDDOWN(end);
    freelist = 0;
    // 采用从高地址向低地址遍历，这样配合按地址有序插入的 free_page，
    // 每次都在链表头插入，避免 O(n^2) 构建导致启动非常慢
    if (managed_end > managed_start) {
        for (uint64_t p = managed_end - PGSIZE; p + 1 >= managed_start; p -= PGSIZE) {
            free_page((void *)PA2KVA(p));
            if (p == managed_start)
                break;
        }
    }
    printf("pmm_init: physical pages from %p to %p\n", (void *)managed_start, (void *)managed_end);
}

// 释放一个物理页
void free_page(void *pa) {
    uint64_t addr = KVA2PA(pa);
    if ((addr % PGSIZE) != 0)//页对齐检查
        return;
    if (addr < managed_start || addr + PGSIZE > managed_end)//地址范围检查
        return;
    struct run *r = (struct run *)pa;
    // 按地址有序插入，便于寻找连续页并能简单避免重复释放
    struct run **pp = &freelist;
    while (*pp && (uint64_t)(*pp) < (uint64_t)r) {
        if (*pp == r)
            return; // 避免重复释放
        pp = &(*pp)->next;
    }
    if (*pp == r)
        return;
    r->next = *pp;
    *pp = r;
}

// 分配连续 n 页（可选接口）
void *alloc_pages(int n) {
    if (n <= 0)
        return 0;
    struct run dummy = {.next = freelist};
    struct run *prev = &dummy;
    struct run *cur = freelist;
    while (cur) {
        int count = 1;
        struct run *run_end = cur;
        struct run *iter = cur;
        while (count < n) {
            struct run *next = iter->next;
            if (!next || ((uint64_t)next != (uint64_t)iter + PGSIZE))
                break;
            iter = next;
            run_end = next;
            count++;
        }
        if (count == n) {
            prev->next = run_end->next;
            freelist = dummy.next;
            void *addr = (void *)cur;
            memset(addr, 0, (size_t)n * PGSIZE);
            return addr;
        }
        prev = cur;
        cur = cur->next;
    }
    return 0;
}

// 分配一个物理页
void *alloc_page(void) {
    return alloc_pages(1);
}

