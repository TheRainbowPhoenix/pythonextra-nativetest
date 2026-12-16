.text
.global switch_stack
switch_stack:
    sts.l pr,@-r15
    .irp n,14,13,12,11,10,9,8
    mov.l r\n,@-r15
    .endr
    mov.l r15,@r4
    mov r5,r15
    .irp n,8,9,10,11,12,13,14
    mov.l @r15+,r\n
    .endr
    lds.l @r15+,pr
    rts
    nop
