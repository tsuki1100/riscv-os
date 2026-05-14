/* user/user.ld - 用户态程序链接脚本 */
ENTRY(_start)

SECTIONS
{
    /* 用户态程序入口地址 */
    . = 0x1000;
    
    .text : {
        _start = .;
        *(.text .text.*)
        *(.srodata .srodata.*)
        *(.rodata .rodata.*)
        _etext = .;
    }
    
    . = ALIGN(0x1000);
    
    .data : {
        _sdata = .;
        *(.data .data.*)
        _edata = .;
    }
    
    . = ALIGN(0x1000);
    
    .bss : {
        _sbss = .;
        *(.bss .bss.*)
        *(COMMON)
        _ebss = .;
    }
    
    /DISCARD/ : { *(.eh_frame) }
}

