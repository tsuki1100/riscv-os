// M 模式 trap 入口：负责保存/恢复通用寄存器并调用 C 语言的 kerneltrap()

    .section .text
    .globl kernelvec
    .align 2

// 使用与 xv6 类似的栈布局，总计 256 字节。
// 每个寄存器的偏移定义，便于阅读与维护。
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
.set FRAME_SIZE, 256

kernelvec:
    addi sp, sp, -FRAME_SIZE      // 为保存上下文腾出栈空间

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

    call kerneltrap              // 进入 C 语言的 trap 处理逻辑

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

    addi sp, sp, FRAME_SIZE      // 释放栈空间
    mret                         // 返回被中断的位置


