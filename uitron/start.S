.section .text.start,"ax"
.global _start
_start:
    mov.l .Lmask,r0
    ldc r0,sr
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
    trapa #32
3:  bra 3b
    nop
.align 2
.Lmask: .long 0x400000f0
.Lstack: .long 0x8cfcfff0
.Lbss: .long __bss_start
.Lend: .long __bss_end
.Lvbr: .long vectors
.Lmain: .long cpuini

.section .vectors,"ax"
.align 8
.global vectors
vectors:
.org 0x100
    mov.l .Lex,r0
    mov.l @r0,r0
    mov.l .Ltrap,r1
    cmp/eq r1,r0
    bt 9f
    bra fault
    nop
9:
    bra save
    nop
.align 2
.Lex: .long 0xff000024
.Ltrap: .long 0x160
fault:
    mov.l .Ltx,r1
    mov #33,r0
    mov.b r0,@r1
1:  bra 1b
    nop
.align 2
.Ltx: .long 0xa441000c
.org 0x400
    bra fault
    nop
.org 0x600
    mov.l .Lint,r0
    mov.l @r0,r0
    mov.l .Ltmu,r1
    cmp/eq r1,r0
    bt save
    mov.l .Ltmu1,r1
    cmp/eq r1,r0
    bt save
    mov.l .Lkiu,r1
    cmp/eq r1,r0
    bt save
    mov.l .Lpen,r1
    cmp/eq r1,r0
    bt save
    mov.l .Lpri,r1
    cmp/eq r1,r0
    bf irq_fault
    bra save
    nop
irq_fault:
    bra fault
    nop
.align 2
.Lint: .long 0xff000028
.Ltmu: .long 0x400
.Ltmu1: .long 0x420
.Lkiu: .long 0xbe0
.Lpri: .long 0xaa0
.Lpen: .long 0x700
/* Bank 1 holds the event. Save bank 0 in the 7002 register order. */
save:
    add #-12,r15
    stc.l ssr,@-r15
    stc.l spc,@-r15
    sts.l pr,@-r15
    .irp n,7,6,5,4,3,2,1,0
    stc.l r\n\()_bank,@-r15
    .endr
    mov.l r14,@-r15
    stc.l gbr,@-r15
    mov.l r13,@-r15
    sts.l macl,@-r15
    mov.l r12,@-r15
    sts.l mach,@-r15
    .irp n,11,10,9,8
    mov.l r\n,@-r15
    .endr
    mov r15,r4
    mov r0,r5
    mov.l .Lirqstack,r15
    mov.l .Ldispatch,r1
    jsr @r1
    nop
    mov r0,r15
    .irp n,8,9,10,11
    mov.l @r15+,r\n
    .endr
    lds.l @r15+,mach
    mov.l @r15+,r12
    lds.l @r15+,macl
    mov.l @r15+,r13
    ldc.l @r15+,gbr
    mov.l @r15+,r14
    .irp n,0,1,2,3,4,5,6,7
    ldc.l @r15+,r\n\()_bank
    .endr
    lds.l @r15+,pr
    ldc.l @r15+,spc
    ldc.l @r15+,ssr
    rte
    add #12,r15
.align 2
.Ldispatch: .long dispatch
.Lirqstack: .long 0x8cfbfff0
