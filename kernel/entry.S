    .section .text
    .globl _start
    .p2align 2
    
_start:
    /*从M模式跳到这里开始执行*/
    li      t0, 0x10000000   
    li      t1, 'S'
    sb      t1, 0(t0)        

    /*设置栈指针：stack_top 在链接脚本中定义*/
    la      sp, stack_top

    /*验证栈已设置*/
    li      t1, 'P'
    sb      t1, 0(t0)

   /*清零 BSS 段*/
    la      t0, _sbss        
    la      t1, _ebss        
1:  beq     t0, t1, 2f       /* 如果相等则跳出 */
    sb      zero, 0(t0)
    addi    t0, t0, 1
    j       1b 
2:

    /*按照调用约定，a0..a7 作为参数/返回值寄存器 */
    call    main

hang:
    wfi                     
    j       hang

