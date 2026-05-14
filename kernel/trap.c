#include "riscv.h"
#include "printf.h"
#include "trap.h"
#include "sbi.h"
#include "mm.h"
#include "proc.h"
#include "syscall.h"

#define MAX_IRQ 64              //最多处理64种中断
#define MAX_SHARED_HANDLERS 4   //每个IRQ最多安排4个handler

extern void kernelvec(void);    //汇编trap入口

#define IRQ_S_TIMER 5           //定时器终端编号5
#define TIMER_INTERVAL 100000UL //定时器每10ms触发一次

//单个处理函数：函数指针 + 优先级
typedef struct {
    interrupt_handler_t handler;
    int priority;  //越大优先级越高
} irq_handler_entry_t;

//单核IRQ台账
typedef struct {
    irq_handler_entry_t handlers[MAX_SHARED_HANDLERS]; //所有处理者
    int count;          // 已注册的处理者数量
    int irq_priority;   // 该IRQ的整体优先级，暂未使用
} irq_desc_t;

static irq_desc_t irq_table[MAX_IRQ]; // 总台账：本地中断向量表
static int nesting_enabled = 0;       // 是否允许中断嵌套,0：禁止；1：允许
static int nesting_depth = 0;         // 当前中断嵌套深度（>0 表示在中断上下文中）
static volatile uint64_t tick_count = 0; // 系统 tick 计数（被 timer handler 递增）

extern pagetable_t kernel_pagetable;  //内核页表，页故障时使用


// 默认中断处理函数：打印一行警告，方便发现未注册的中断
static void default_interrupt_handler(void) {
    printf("WARN: unhandled interrupt\n");
}

// 初始化中断子系统：
void trap_init(void) {
    for (int i = 0; i < MAX_IRQ; i++) {
        irq_table[i].count = 0;
        irq_table[i].irq_priority = 0;
        for (int j = 0; j < MAX_SHARED_HANDLERS; j++) {
            irq_table[i].handlers[j].handler = default_interrupt_handler;
            irq_table[i].handlers[j].priority = 0;
        }
    }
    nesting_enabled = 0;
    nesting_depth = 0;
    // 使用stvec,设置 S 模式 trap 向量入口是kernelvec
    w_stvec((uint64_t)kernelvec);
}

// 对某个 IRQ 的 handler 按优先级从高到低排序
static void sort_handlers(irq_desc_t *desc) {
    //冒泡排序
    for (int i = 0; i < desc->count; i++) {
        for (int j = i + 1; j < desc->count; j++) {
            if (desc->handlers[j].priority > desc->handlers[i].priority) {
                irq_handler_entry_t tmp = desc->handlers[i];
                desc->handlers[i] = desc->handlers[j];
                desc->handlers[j] = tmp;
            }
        }
    }
}

// 注册中断处理函数
void register_interrupt(int irq, interrupt_handler_t h, int priority) {
    if (irq < 0 || irq >= MAX_IRQ || h == 0)
        return;
    irq_desc_t *desc = &irq_table[irq];
    //handler已满：
    if (desc->count >= MAX_SHARED_HANDLERS) {
        printf("WARN: irq %d handler table full\n", irq);
        return;
    }
    // 避免重复注册同一函数
    for (int i = 0; i < desc->count; i++) {
        if (desc->handlers[i].handler == h)
            return;
    }
    desc->handlers[desc->count].handler = h;
    desc->handlers[desc->count].priority = priority;
    desc->count++;
    sort_handlers(desc);//重新按照优先级排序
}

// 注销中断处理函数
void unregister_interrupt(int irq, interrupt_handler_t h) {
    if (irq < 0 || irq >= MAX_IRQ)
        return;
    irq_desc_t *desc = &irq_table[irq];
    for (int i = 0; i < desc->count; i++) {
        if (desc->handlers[i].handler == h) {
            for (int j = i; j < desc->count - 1; j++) {
                desc->handlers[j] = desc->handlers[j + 1]; //后面的往前挪
            }
            desc->count--;
            break;
        }
    }
    if (desc->count == 0) {
        desc->handlers[0].handler = default_interrupt_handler;
        desc->handlers[0].priority = 0;
    }
}

// 打开指定中断号
void enable_interrupt(int irq) {
    if (irq < 0 || irq >= MAX_IRQ)
        return;
    uint64_t s = r_sie();
    s |= (1UL << irq);
    w_sie(s);
}

// 关闭指定中断号
void disable_interrupt(int irq) {
    if (irq < 0 || irq >= MAX_IRQ)
        return;
    uint64_t s = r_sie();
    s &= ~(1UL << irq);
    w_sie(s);
}

// 设置某个 IRQ 的整体优先级,当前还未实现，在后面进行扩展
void set_interrupt_priority(int irq, int priority) {
    if (irq < 0 || irq >= MAX_IRQ)
        return;
    irq_table[irq].irq_priority = priority;
}

// 允许/禁止中断嵌套，0禁止：
void allow_interrupt_nesting(int enable) {
    nesting_enabled = enable ? 1 : 0;
}

// 返回当前是否在中断上下文中（嵌套深度 > 0）：
int in_interrupt_context(void) {
    return nesting_depth;
}

// 打开全局中断，允许CPU接收所有中断，设置 sstatus.MIE
static void enable_global_interrupts(void) {
    uint64_t s = r_sstatus();
    w_sstatus(s | SSTATUS_SIE);
}

// 关闭全局中断：清除 sstatus.MIE
static void disable_global_interrupts(void) {
    uint64_t s = r_sstatus();
    w_sstatus(s & ~SSTATUS_SIE);
}

static void timer_interrupt_handler(void) {
    tick_count++;
    scheduler_on_tick();
    sbi_set_timer(r_time() + TIMER_INTERVAL);
}

//时钟中断数
uint64_t timer_ticks(void) {
    return tick_count;
}

void timer_init(void) {
    register_interrupt(IRQ_S_TIMER, timer_interrupt_handler, 10);//注册定时器中断处理函数，优先级为10
    enable_interrupt(IRQ_S_TIMER);
    sbi_set_timer(r_time() + TIMER_INTERVAL);
    // 开启全局 S 模式中断
    uint64_t s = r_sstatus();
    w_sstatus(s | SSTATUS_SIE);
}

// 根据 irq 号分发中断：
void dispatch_interrupt(int irq) {
    if (irq < 0 || irq >= MAX_IRQ)
        return;
    irq_desc_t *desc = &irq_table[irq];
    if (desc->count == 0) {
        default_interrupt_handler();
        return;
    }
    nesting_depth++;
    if (nesting_enabled && nesting_depth == 1)  //允许中断嵌套
        enable_global_interrupts();             //打开全局中断开关
    for (int i = 0; i < desc->count; i++) {
        if (desc->handlers[i].handler) 
            desc->handlers[i].handler();       //进行中断处理
    }
    //处理完成，关闭中断开关
    if (nesting_enabled && nesting_depth == 1)
        disable_global_interrupts(); 
    nesting_depth--;
}

//栈溢出，卡死报警
void trap_stack_overflow(uint64_t bad_sp) {
    printf("PANIC: interrupt stack overflow, sp=%p\n", (void *)bad_sp);
    for (;;)
        ;
}

//页故障处理：内存访问错误：
static int resolve_page_fault(uint64_t fault_addr, int perm) {
    if (fault_addr >= MAXVA)
        return -1;
    uint64_t va = PGROUNDDOWN(fault_addr);  //地址对齐到页大小
    void *page = alloc_page();
    if (!page)                              //页面分配错误
        return -1;
    if (map_region(kernel_pagetable, va, KVA2PA(page), PGSIZE, perm) < 0) {
        free_page(page);                     //新分配的页映射失败
        return -1;
    }
    sfence_vma();                           //刷新TLB
    return 0;
}

//异常处理：
static void handle_syscall(struct trapframe *tf);//系统调用处理函数
static void handle_illegal_instruction(struct trapframe *tf);//非法指令处理函数
static void handle_instruction_page_fault(struct trapframe *tf);//指令页故障处理函数
static void handle_load_page_fault(struct trapframe *tf);//加载页故障处理函数
static void handle_store_page_fault(struct trapframe *tf);//存储页故障处理函数
static void trap_fatal(const char *msg, struct trapframe *tf); //卡死

//异常总处理函数：
void handle_exception(struct trapframe *tf) {
    uint64_t cause = tf->scause;
    switch (cause) {
    case 2: // 非法指令
        handle_illegal_instruction(tf);
        break;
    case 8: // 用户模式环境调用（system call）
        handle_syscall(tf);
        break;
    case 12: // 指令页故障
        handle_instruction_page_fault(tf);
        break;
    case 13: // 加载页故障
        handle_load_page_fault(tf);
        break;
    case 15: // 存储页故障
        handle_store_page_fault(tf);
        break;
    default:
        printf("PANIC: unknown exception, scause=%lu sepc=0x%lx stval=0x%lx\n",
               cause, tf->sepc, tf->stval);
        for (;;)
            ;
    }
}

//系统调用处理，调用系统调用分发函数，处理完成后继续执行：
static void handle_syscall(struct trapframe *tf) {
    extern void syscall_dispatch(struct trapframe *tf);
    uint64_t old_sepc = tf->sepc;  // 保存原始 sepc
    syscall_dispatch(tf);
    
    // 如果程序位置没改，就跳过系统调用指令
    // 比如exec系统调用会改位置，就不用跳
    if (tf->sepc == old_sepc) {
        tf->sepc += 4;  // 跳过 ecall 指令
    }
    // sepc 的写入在 kernelvec.S 中通过 sret 自动完成
}

//非法指令处理函数，致命错误，导致卡死：
static void handle_illegal_instruction(struct trapframe *tf) {
    trap_fatal("Illegal instruction", tf);
}


//指令页故障处理函数，页故障函数处理不了就卡死：
static void handle_instruction_page_fault(struct trapframe *tf) {
    if (resolve_page_fault(tf->stval, PTE_R | PTE_X) == 0)
        return;
    trap_fatal("Instruction page fault", tf);
}

//加载页故障处理函数，页故障函数处理不了就卡死：
static void handle_load_page_fault(struct trapframe *tf) {
    if (resolve_page_fault(tf->stval, PTE_R | PTE_W) == 0)
        return;
    trap_fatal("Load page fault", tf);
}

//存储页故障处理函数，页故障函数处理不了就卡死：
static void handle_store_page_fault(struct trapframe *tf) {
    if (resolve_page_fault(tf->stval, PTE_R | PTE_W) == 0)
        return;
    trap_fatal("Store page fault", tf);
}

// 致命错误处理：打印错误信息，卡死
static void trap_fatal(const char *msg, struct trapframe *tf) {
    printf("PANIC: %s (sepc=0x%lx stval=0x%lx scause=%lu)\n",
           msg, tf->sepc, tf->stval, tf->scause);
    for (;;)
        ;
}

// C 语言层面的 trap 入口，由 kernelvec 调用
void kerneltrap(struct trapframe *tf) {
    // 检查 trap 是否来自用户态
    int user_mode = (tf->sstatus & SSTATUS_SPP) == 0;
    
    uint64_t cause = tf->scause;
    if (cause & (1ULL << 63)) {        //是中断
        int irq = (int)(cause & 0xff); // 中断号
        dispatch_interrupt(irq);
    } else {                           //是异常
        handle_exception(tf);
    }
    
    // 如果 trap 来自用户态，标记需要返回到用户态
    if (user_mode) {
        // 设置返回到用户态的标志
        // 清除 SPP 位（返回到 U-mode）
        tf->sstatus &= ~SSTATUS_SPP;
        // 设置 SPIE 位（恢复中断使能）
        tf->sstatus |= SSTATUS_SPIE;
    }
    
    //检查是否需要进程切换
    if (scheduler_need_resched())
        yield();

    //检查当前进程是否被杀死
    check_killed();
}



