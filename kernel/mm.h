// kernel/mm.h
#ifndef MM_H
#define MM_H

#include <stdint.h>
#include "riscv.h"

void pmm_init(uint64_t start, uint64_t end);
void *alloc_page(void);
void *alloc_pages(int n);
void free_page(void *page);
pagetable_t create_pagetable(void);
pte_t *walk_create(pagetable_t pagetable, uint64_t va);
pte_t *walk_lookup(pagetable_t pagetable, uint64_t va);
int map_page(pagetable_t pt, uint64_t va, uint64_t pa, int perm);
int map_region(pagetable_t pt, uint64_t va, uint64_t pa, uint64_t sz, int perm);
int unmap_pages(pagetable_t pt, uint64_t va, uint64_t sz, int do_free);
uint64_t walkaddr(pagetable_t pt, uint64_t va);
void destroy_pagetable(pagetable_t pt);
void destroy_pagetable_full(pagetable_t pt);
void dump_pagetable(pagetable_t pt, int level);
void kvminit(void);
void kvminithart(void);
pagetable_t copy_pagetable(pagetable_t old);
int setup_user_pagetable(pagetable_t pagetable, uint64_t entry, uint64_t stack_top);

#endif

