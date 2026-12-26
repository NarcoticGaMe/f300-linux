SECTIONS { . = 0; .text : { *(.avvio) *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) } }
