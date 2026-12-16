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
2:  mov.l .Lmain,r0
    jsr @r0
    nop
3:  bra 3b
    nop
.align 2
.Lmask: .long 0x400000f0
.Lstack: .long 0x8cfcfff0
.Lbss: .long __bss_start
.Lend: .long __bss_end
.Lmain: .long terminal
