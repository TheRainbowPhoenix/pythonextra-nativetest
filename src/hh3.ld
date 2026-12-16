OUTPUT_ARCH(sh)
ENTRY(addin)
PHDRS { boot PT_LOAD FLAGS(7); }
SECTIONS {
  . = 0x8c052800;
  .text : { KEEP(*(.text.start)) *(.text*) *(.rodata*) } :boot
  . = ALIGN(256);
  .vectors : { KEEP(*(.vectors)) } :boot
  .data : { *(.data*) } :boot
  . = ALIGN(4);
  __bss_start = .;
  .bss (NOLOAD) : { *(.bss*) *(COMMON) . = ALIGN(4); } :boot
  __bss_end = .;
  ASSERT(__bss_end <= 0x8c1bea50, "firmware exceeds launcher reservation")
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
