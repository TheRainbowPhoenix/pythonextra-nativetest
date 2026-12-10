/* SH4 big-endian, freestanding, no FPU. ExQlem -kernel initializes SR. */
.section .text.start,"ax"
.global _start
_start:
    mov.l .Lstack,r15
    mov.l .Lbss,r1
    mov.l .Lend,r2
    mov #0,r0
1:  cmp/hs r2,r1
    bt 2f
    mov.l r0,@r1
    bra 1b
    add #4,r1
2:  mov.l .Lvbr,r0
    ldc r0,vbr
    mov.l .Lmain,r0
    jsr @r0
    nop
3:  sleep
    bra 3b
    nop
.align 2
.Lstack: .long 0x8cfcfff0 /* below HH3 firmware; not in gint's VBR */
.Lbss: .long __bss_start
.Lend: .long __bss_end
.Lvbr: .long vectors
.Lmain: .long firmware_main
.section .vectors,"ax"
.align 8
.global vectors
vectors:
.space 0x100
    bra fault
    nop
.space 0x2fc
    bra fault
    nop
.space 0x1fc
    bra irq
    nop
irq:
    mov.l .Lintevt,r0
    mov.l @r0,r0
    mov.l .Lscifevt,r1
    cmp/eq r1,r0
    bf fault
    sts.l pr,@-r15
    sts.l mach,@-r15
    sts.l macl,@-r15
    mov.l .Lscifirq,r0
    jsr @r0
    nop
    lds.l @r15+,macl
    lds.l @r15+,mach
    lds.l @r15+,pr
    rte
    nop
.align 2
.Lintevt: .long 0xff000028
.Lscifevt: .long 0xc00
.Lscifirq: .long os_serial_irq
fault:
    mov.l .Lfstack,r15
    stc spc,r4
    stc ssr,r5
    mov.l .Levt,r0
    mov.l @r0,r6
    mov.l .Ltea,r0
    mov.l @r0,r7
    mov.l .Lfault,r0
    jsr @r0
    nop
4:  sleep
    bra 4b
    nop
.align 2
.Lfstack: .long 0x8cfbfff0 /* separate emergency stack */
.Levt: .long 0xff000024
.Ltea: .long 0xff00000c
.Lfault: .long firmware_fault
