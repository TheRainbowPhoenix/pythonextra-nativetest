/* SH4, big endian. VBR is the image base. */
.section .text.start,"ax"
.global _start
_start:
    mov.l .Lmask,r0
    ldc r0,sr
    mov.l .Lbase,r0
    ldc r0,vbr
    mov.l .Lstack,r15
    mov.l .Lbss,r1
    mov.l .Lend,r2
    mov #0,r0
1:  cmp/hs r2,r1
    bt 2f
    mov.l r0,@r1
    bra 1b
    add #4,r1
2:  mov.l .Lboot,r0
    jmp @r0
    nop
.align 2
.Lmask:  .long 0x400000f0
.Lbase:  .long _start
.Lstack: .long stack_top
.Lbss:   .long bss_start
.Lend:   .long stack_top
.Lboot:  .long boot

/* The only system call. Its argument is in r4. */
.global dly_tsk
dly_tsk:
    trapa #32
    rts
    nop

.org 0x100
    mov.l .Lex,r0
    mov.l @r0,r5
    bra save
    nop
.align 2
.Lex: .long 0xff000024

/* The CPU selected bank 1 on exception entry. Save the task's bank 0. */
save:
    stc.l ssr,@-r15
    stc.l spc,@-r15
    sts.l pr,@-r15
    sts.l mach,@-r15
    sts.l macl,@-r15
    .irp n,14,13,12,11,10,9,8
    mov.l r\n,@-r15
    .endr
    .irp n,7,6,5,4,3,2,1,0
    stc.l r\n\()_bank,@-r15
    .endr
    mov r15,r4
    mov.l .Lschedule,r0
    jsr @r0
    nop

    /* This single assignment changes tasks. */
    mov r0,r15
    .irp n,0,1,2,3,4,5,6,7
    ldc.l @r15+,r\n\()_bank
    .endr
    .irp n,8,9,10,11,12,13,14
    mov.l @r15+,r\n
    .endr
    lds.l @r15+,macl
    lds.l @r15+,mach
    lds.l @r15+,pr
    ldc.l @r15+,spc
    ldc.l @r15+,ssr
    rte
    nop
.align 2
.Lschedule: .long schedule

.org 0x400
1:  bra 1b       /* Unexpected TLB miss. */
    nop

.org 0x600
    mov.l .Lint,r0
    mov.l @r0,r5
    bra save
    nop
.align 2
.Lint: .long 0xff000028
