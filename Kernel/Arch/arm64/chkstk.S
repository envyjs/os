.text
.align 4
.global __chkstk
__chkstk:
    cbz x15, 2f
    mov x9, sp
    lsl x10, x15, #4
    sub x10, x9, x10
1:
    sub x9, x9, #4096
    cmp x9, x10
    b.lo 2f
    str xzr, [x9]
    b 1b
2:
    str xzr, [x10]
    ret
