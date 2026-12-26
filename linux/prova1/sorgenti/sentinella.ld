SECTIONS { . = 0x30100000; .text : { *(.avvio) *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) } }
