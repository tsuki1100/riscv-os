ENTRY(_start)

SECTIONS
{
  /* 起始地址：QEMU virt 上内核的默认加载地址 (OpenSBI handoff = 0x8020_0000) */
  . = 0x80200000;

  .text : {
    _start = .;           /* entry point */
    *(.text .text.*)
    *(.srodata .srodata.*)
    *(.rodata .rodata.* .rdata .rdata.*)
    _etext = .;
  }

  /* 对齐到页边界，确保 .data 起始地址页对齐，便于建立页表映射 */
  . = ALIGN(0x1000);

  /* 已初始化数据 */
  .data : {
    _sdata = .;
    *(.data .data.*)
    _edata = .;
  }

  /* 未初始化数据 + 栈，同样页对齐 */
  . = ALIGN(0x1000);
  _sbss = .;
  .bss (NOLOAD) : {
    *(.bss .bss.*)
    *(COMMON)
    /* 16KB 栈空间 */
    PROVIDE(stack_bottom = .);
    . = . + 16K;
    PROVIDE(stack_top = .);
  }
  _ebss = .;

  /* 丢掉调试信息 */
  /DISCARD/ : { *(.eh_frame) }

  PROVIDE(end = .);
  PROVIDE(etext = _etext);
}

