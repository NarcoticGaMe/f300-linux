SECTIONS { . = 0x30110000; .text : { *(.avvio) *(.text*) *(.rodata*) } .data : { *(.data*) *(.bss*) } }
