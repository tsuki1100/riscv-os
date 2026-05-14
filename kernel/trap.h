#ifndef TRAP_H
#define TRAP_H

#include <stdint.h>

// 中断/异常处理框架的对外接口声明

// 中断处理函数类型：
typedef void (*interrupt_handler_t)(void);

// 中断/异常发生时保存的上下文字段（与 kernelvec.S 中的存储顺序保持一致）
struct trapframe {
    uint64_t ra;
    uint64_t gp;
    uint64_t tp;
    uint64_t t0;
    uint64_t t1;
    uint64_t t2;
    uint64_t s0;
    uint64_t s1;
    uint64_t a0;
    uint64_t a1;
    uint64_t a2;
    uint64_t a3;
    uint64_t a4;
    uint64_t a5;
    uint64_t a6;
    uint64_t a7;
    uint64_t s2;
    uint64_t s3;
    uint64_t s4;
    uint64_t s5;
    uint64_t s6;
    uint64_t s7;
    uint64_t s8;
    uint64_t s9;
    uint64_t s10;
    uint64_t s11;
    uint64_t t3;
    uint64_t t4;
    uint64_t t5;
    uint64_t t6;
    uint64_t sepc;
    uint64_t sstatus;
    uint64_t stval;
    uint64_t scause;
    uint64_t sp;        // user/kernel stack pointer for context switching
};

// 初始化中断子系统
void trap_init(void);

// 注册 / 注销中断处理函数
void register_interrupt(int irq, interrupt_handler_t h, int priority);
void unregister_interrupt(int irq, interrupt_handler_t h);

// 打开/关闭指定中断源
void enable_interrupt(int irq);
void disable_interrupt(int irq);

// 设置某个 IRQ 的整体优先级
void set_interrupt_priority(int irq, int priority);

// 允许/禁止中断嵌套：
// enable=1 时，在第一次进入中断处理时会短暂重新打开全局中断位，允许高优先级中断抢占；
// enable=0 时，禁止中断嵌套（默认）。
void allow_interrupt_nesting(int enable);

// 返回当前是否处于中断上下文中（嵌套深度 > 0）
int  in_interrupt_context(void);

// 由 trap 入口代码调用，根据 irq 号分发给已注册的中断处理函数
void dispatch_interrupt(int irq);
void timer_init(void);
uint64_t timer_ticks(void);
void trap_stack_overflow(uint64_t bad_sp);

void handle_exception(struct trapframe *tf);

// 测试接口
void test_timer_interrupt(void);
void test_exception_handling(void);
void test_interrupt_overhead(void);

#endif


