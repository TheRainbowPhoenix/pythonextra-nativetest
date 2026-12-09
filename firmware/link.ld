OUTPUT_FORMAT("elf32-sh")
OUTPUT_ARCH(sh)
ENTRY(_start)
PHDRS { boot PT_LOAD FLAGS(7); }
SECTIONS {
  . = 0x8cfd0000;
  .text : { KEEP(*(.text.start)) *(.text*) *(.rodata*) } :boot
  . = ALIGN(256);
  .vectors : { KEEP(*(.vectors)) } :boot
  .data : { *(.data*) } :boot
  . = ALIGN(4);
  __bss_start = .;
  .bss (NOLOAD) : { *(.bss*) *(COMMON) . = ALIGN(4); } :boot
  __bss_end = .;
  ASSERT(__bss_end <= 0x8cff0000, "firmware exceeds launcher reservation")
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
