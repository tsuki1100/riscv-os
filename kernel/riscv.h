#ifndef RISCV_H
#define RISCV_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

// ========== 常量定义 ==========
#define PGSIZE 4096 //页大小,每页4KB
#define MAXVA (1L << (9 + 9 + 9 + 12)) // 512GB，虚地址空间大小
#define PHYSTOP 0x88000000UL          // 物理内存上界（与硬件配置保持一致）

// 页表项标志位
#define PTE_V (1L << 0)   // 有效位
#define PTE_R (1L << 1) // 读权限
#define PTE_W (1L << 2) // 写权限
#define PTE_X (1L << 3) // 执行权限
#define PTE_U (1L << 4) // 用户权限，用户态可访问

#define MSTATUS_MIE (1UL << 3) // mstatus 中断使能位

// 地址相关宏
//从虚地址提取各级页表索引
#define PXSHIFT(level) (12 + (9 * (level))) // 每级页表索引偏移量
#define PX(level, va) ((((uint64_t)(va)) >> PXSHIFT(level)) & 0x1FF) // 提取第level级页表索引
//页表项和虚地址的转换
#define PTE2PA(pte) (((pte) >> 10) << 12) // 将页表项转换为物理地址
#define PA2PTE(pa) ((((uint64_t)(pa)) >> 12) << 10) // 将物理地址转换为页表项
#define PTE_FLAGS(pte) ((pte) & 0x3FF) // 提取页表项的标志位

// 对齐宏
#define PGROUNDUP(sz) (((sz) + PGSIZE - 1) & ~(PGSIZE - 1)) // 向上对齐到页边界
#define PGROUNDDOWN(a) (((a)) & ~(PGSIZE - 1)) // 向下对齐到页边界

// 物理地址与内核直映虚拟地址转换（当前恒等映射）
#define PA2KVA(pa) ((void *)((uint64_t)(pa)))
#define KVA2PA(kva) ((uint64_t)(kva))

// ========== 页表相关类型 ==========
//页表项
typedef uint64_t pte_t;
//页表的物理地址
typedef uint64_t* pagetable_t;

// ========== RISC-V 特权寄存器操作 ==========
//写入satp寄存器，更换页表根
static inline void w_satp(uint64_t x) {
    asm volatile("csrw satp, %0" : : "r"(x));
}
//刷新TLB
static inline void sfence_vma() {
    asm volatile("sfence.vma zero, zero");
}

// 读取/写入 S 模式中断相关寄存器
// 说明：
// - sie/sip     控制和反映各个 S 级中断源（软中断、时钟中断、外部中断等）
// - sstatus     包含 S 模式全局中断使能位 SIE
// - scause      trap 原因（最高位表示中断/异常，其余为原因编码）
// - sepc        trap 返回地址
// - stvec       S 模式 trap 向量基址

//读取sie寄存器
static inline uint64_t r_sie(void) {
    uint64_t x;
    asm volatile("csrr %0, sie" : "=r"(x));
    return x;
}

//写入sie寄存器
static inline void w_sie(uint64_t x) {
    asm volatile("csrw sie, %0" : : "r"(x));
}

//读取sip寄存器
static inline uint64_t r_sip(void) {
    uint64_t x;
    asm volatile("csrr %0, sip" : "=r"(x));
    return x;
}

//读取sstatus寄存器
static inline uint64_t r_sstatus(void) {
    uint64_t x;
    asm volatile("csrr %0, sstatus" : "=r"(x));
    return x;
}

//写入sstatus寄存器
static inline void w_sstatus(uint64_t x) {
    asm volatile("csrw sstatus, %0" : : "r"(x));
}

//读取scause寄存器
static inline uint64_t r_scause(void) {
    uint64_t x;
    asm volatile("csrr %0, scause" : "=r"(x));
    return x;
}

//读取sepc寄存器
static inline uint64_t r_sepc(void) {
    uint64_t x;
    asm volatile("csrr %0, sepc" : "=r"(x));
    return x;
}

//写入sepc寄存器
static inline void w_sepc(uint64_t x) {
    asm volatile("csrw sepc, %0" : : "r"(x));
}

//写入stvec寄存器
static inline void w_stvec(uint64_t x) {
    asm volatile("csrw stvec, %0" : : "r"(x));
}

// sstatus 标志位
#define SSTATUS_SIE (1UL << 1)  // S 模式中断使能位
#define SSTATUS_SPIE (1UL << 5) // 之前的 S 模式中断使能位（用于 sret 恢复）
#define SSTATUS_SPP (1UL << 8) // 之前的特权级（0=U-mode, 1=S-mode）

// 读取 time CSR（mtime）
static inline uint64_t r_time(void) {
    uint64_t x;
    asm volatile("csrr %0, time" : "=r"(x));
    return x;
}


// ========== Sv39 模式 satp 格式 ==========
//模式号为8
#define SATP_SV39 (8L << 60)
#define MAKE_SATP(pagetable) (SATP_SV39 | (((uint64_t)(pagetable)) >> 12))

#endif

