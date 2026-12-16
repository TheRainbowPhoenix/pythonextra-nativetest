/* Cooperative SH C-ABI context switch, no FPU, no interrupt frame. */
.section .text,"ax"
.global ui_switch
.type ui_switch,@function
ui_switch:
    mov.l r8,@-r15
    mov.l r9,@-r15
    mov.l r10,@-r15
    mov.l r11,@-r15
    mov.l r12,@-r15
    mov.l r13,@-r15
    mov.l r14,@-r15
    sts.l pr,@-r15
    mov.l r15,@r4
    mov.l @r5,r15
    lds.l @r15+,pr
    mov.l @r15+,r14
    mov.l @r15+,r13
    mov.l @r15+,r12
    mov.l @r15+,r11
    mov.l @r15+,r10
    mov.l @r15+,r9
    mov.l @r15+,r8
    rts
    nop
.size ui_switch,.-ui_switch
.section .note.GNU-stack,"",@progbits
