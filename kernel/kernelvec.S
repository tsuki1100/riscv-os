//系统调用和中断都进入这里
//都进行相关寄存器的保存、栈检查
//系统调用回到用户态
    .section .text
    .globl kernelvec
    .align 2

    .extern stack_bottom
    .extern stack_top

// 设置与XV6类似的栈布局 偏移：
.set RA, 0
.set GP, 8
.set TP, 16
.set T0, 24
.set T1, 32
.set T2, 40
.set S0, 48
.set S1, 56
.set A0, 64
.set A1, 72
.set A2, 80
.set A3, 88
.set A4, 96
.set A5, 104
.set A6, 112
.set A7, 120
.set S2, 128
.set S3, 136
.set S4, 144
.set S5, 152
.set S6, 160
.set S7, 168
.set S8, 176
.set S9, 184
.set S10,192
.set S11,200
.set T3, 208
.set T4, 216
.set T5, 224
.set T6, 232
.set SEPC_OFF, 240
.set SSTATUS_OFF, 248
.set STVAL_OFF, 256
.set SCAUSE_OFF, 264
.set SP_OFF, 272
.set FRAME_SIZE, 280

kernelvec:
    addi sp, sp, -FRAME_SIZE      //trapframe使用当前内核栈

    //仅在使用引导栈（stack_bottom ~ stack_top）时才检测溢出。
    //运行在普通进程内核栈时，其地址位于 stack 区间之外，无需此检测。
    addi t2, sp, FRAME_SIZE       // t2 保存“减栈前”的原始 SP
    la t0, stack_bottom
    la t1, stack_top
    bltu t2, t0, 1f               // 如果原始 SP < stack_bottom，说明不在引导栈，跳过检测
    bgeu t2, t1, 1f               // 如果原始 SP >= stack_top，同样跳过检测
    bltu sp, t0, stack_overflow   // 仍在引导栈中且越界，触发溢出处理
1:

    //逐个保存通用寄存器（与 trapframe 结构一一对应）
    sd ra, RA(sp)
    sd gp, GP(sp)
    sd tp, TP(sp)
    sd t0, T0(sp)
    sd t1, T1(sp)
    sd t2, T2(sp)
    sd s0, S0(sp)
    sd s1, S1(sp)
    sd a0, A0(sp)
    sd a1, A1(sp)
    sd a2, A2(sp)
    sd a3, A3(sp)
    sd a4, A4(sp)
    sd a5, A5(sp)
    sd a6, A6(sp)
    sd a7, A7(sp)
    sd s2, S2(sp)
    sd s3, S3(sp)
    sd s4, S4(sp)
    sd s5, S5(sp)
    sd s6, S6(sp)
    sd s7, S7(sp)
    sd s8, S8(sp)
    sd s9, S9(sp)
    sd s10, S10(sp)
    sd s11, S11(sp)
    sd t3, T3(sp)
    sd t4, T4(sp)
    sd t5, T5(sp)
    sd t6, T6(sp)

    //读取关键 CSR，保存到 trapframe（用于 C 层判断和恢复）
    csrr t0, sepc
    sd t0, SEPC_OFF(sp)
    csrr t0, sstatus
    sd t0, SSTATUS_OFF(sp)
    csrr t0, stval
    sd t0, STVAL_OFF(sp)
    csrr t0, scause
    sd t0, SCAUSE_OFF(sp)

    // 保存进入前的 sp（用于exec等场景切换到用户栈）
    addi t2, sp, FRAME_SIZE
    sd t2, SP_OFF(sp)

    mv a0, sp                    //a0 指向 trapframe（struct trapframe*）
    call kerneltrap              //kerneltrap(tf)

    //寄存器恢复：
    ld ra, RA(sp)
    ld gp, GP(sp)
    ld tp, TP(sp)
    ld t0, T0(sp)
    ld t1, T1(sp)
    ld t2, T2(sp)
    ld s0, S0(sp)
    ld s1, S1(sp)
    ld a0, A0(sp)
    ld a1, A1(sp)
    ld a2, A2(sp)
    ld a3, A3(sp)
    ld a4, A4(sp)
    ld a5, A5(sp)
    ld a6, A6(sp)
    ld a7, A7(sp)
    ld s2, S2(sp)
    ld s3, S3(sp)
    ld s4, S4(sp)
    ld s5, S5(sp)
    ld s6, S6(sp)
    ld s7, S7(sp)
    ld s8, S8(sp)
    ld s9, S9(sp)
    ld s10, S10(sp)
    ld s11, S11(sp)
    ld t3, T3(sp)
    ld t4, T4(sp)
    ld t5, T5(sp)
    ld t6, T6(sp)

    //CSR恢复
    ld t0, SEPC_OFF(sp)          // 恢复 sepc
    csrw sepc, t0
    ld t0, SSTATUS_OFF(sp)       // 恢复 sstatus
    csrw sstatus, t0

    // 加载保存的原始 sp（支持切换到用户栈）
    ld sp, SP_OFF(sp)

    // 检查是否需要返回到用户态
    andi t1, t0, 0x100            //检查 SPP 位（第 8 位）
    bnez t1, 1f                   //如果 SPP=1（S-mode），跳转到正常返回

    // 返回到用户态：页表已在 sys_exec 中切换，这里载入用户栈指针
    // sp 已从 trapframe 加载，即为 exec 设置的用户栈顶

1:
    sret                          //返回至被中断指令（S-mode 或 U-mode）

stack_overflow:
    // 栈已溢出，切换到栈底附近的安全位置并调用错误处理
    la sp, stack_bottom
    addi sp, sp, -FRAME_SIZE
    mv a0, sp                    // 将当前 SP 作为参数传入
    call trap_stack_overflow
    j stack_overflow             // trap_stack_overflow 不应返回


