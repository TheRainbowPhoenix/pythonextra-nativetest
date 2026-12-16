/* Cooperative C-ABI switch. Use the observed ROM register slot ordering.
 * The frame is not an asynchronous exception frame; only callee-preserved
 * registers, MACH/MACL/GBR and PR are restored. PC records continuation.
 * Do not change SR/bank bits here. */
.section .text,"ax"
.global ui_switch
.type ui_switch,@function
ui_switch:
    add #-96,r15
    mov.l r8,@r15
    mov.l r9,@(4,r15)
    sts mach,r0
    mov.l r0,@(8,r15)
    mov.l r10,@(12,r15)
    sts macl,r0
    mov.l r0,@(16,r15)
    mov.l r11,@(20,r15)
    stc gbr,r0
    mov.l r0,@(24,r15)
    mov.l r12,@(28,r15)
    mov.l r13,@(32,r15)
    mov.l r14,@(36,r15)
    mov #0,r0
    mov.l r0,@(40,r15)
    mov.l r0,@(44,r15)
    mov.l r0,@(48,r15)
    mov.l r0,@(52,r15)
    mov.l r0,@(56,r15)
    mov.l r0,@(60,r15)
    mov.l r15,@r4
    mov r15,r1
    add #64,r1
    mov.l r0,@r1
    mov.l r0,@(4,r1)
    sts pr,r0
    mov.l r0,@(8,r1)
    mov.l r0,@(12,r1)
    stc sr,r0
    mov.l r0,@(16,r1)
    mov #0,r0
    mov.l r0,@(20,r1)
    mov.l r0,@(24,r1)
    mov.l r0,@(28,r1)
    mov.l @r5,r15
    mov.l @r15,r8
    mov.l @(4,r15),r9
    mov.l @(8,r15),r0
    lds r0,mach
    mov.l @(12,r15),r10
    mov.l @(16,r15),r0
    lds r0,macl
    mov.l @(20,r15),r11
    mov.l @(24,r15),r0
    ldc r0,gbr
    mov.l @(28,r15),r12
    mov.l @(32,r15),r13
    mov.l @(36,r15),r14
    mov r15,r1
    add #64,r1
    mov.l @(8,r1),r0
    lds r0,pr
    add #96,r15
    rts
    nop
.size ui_switch,.-ui_switch
.section .note.GNU-stack,"",@progbits
