OUTPUT_ARCH(sh)
ENTRY(_start)
PHDRS { image PT_LOAD FLAGS(7); }
SECTIONS {
    . = 0x8cfd0000;
    .start : { *(.text.start) } :image
    . = 0x8cfd0400;
    .tlb : { SHORT(0xaffe) SHORT(0x0009) } :image
    . = 0x8cfd0600;
    .irq : { *(.irq) } :image
    .text : { *(.text*) *(.rodata*) } :image
    .data : { *(.data*) } :image
    .bss (NOLOAD) : {
        . = ALIGN(8);
        bss_start = .;
        *(.bss*) *(COMMON)
        . = ALIGN(8);
        . += 512;
        stack_top = .;
    } :image
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
