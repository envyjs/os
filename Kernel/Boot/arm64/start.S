.section .text.boot, "ax"
.global _start
.type _start, %function
_start:
    // QEMU virt may enter at EL2. Drop to EL1h with AArch64 enabled.
    mrs     x0, CurrentEL
    cmp     x0, #0x8
    b.ne    1f
    mov     x0, #(1 << 31)
    msr     hcr_el2, x0
    mov     x0, #0x3c5
    msr     spsr_el2, x0
    adr     x0, 1f
    msr     elr_el2, x0
    eret
1:
    mrs     x0, MPIDR_EL1
    and     x0, x0, #0xff
    cbnz    x0, 4f

    // Initialize the QEMU virt PL011 at 0x09000000 (24 MHz, 115200 8N1).
    movz    x2, #0x0900, lsl #16
    str     wzr, [x2, #0x30]
    mov     w3, #13
    str     w3, [x2, #0x24]
    mov     w3, #1
    str     w3, [x2, #0x28]
    mov     w3, #0x70
    str     w3, [x2, #0x2c]
    mov     w3, #0x301
    str     w3, [x2, #0x30]

    adr     x1, boot_message
2:
    ldrb    w3, [x1], #1
    cbz     w3, 3f
    ldr     w4, [x2, #0x18]
    tbnz    w4, #5, 2b
    str     w3, [x2]
    b       2b
3:
    wfe
    b       3b
4:
    wfe
    b       4b

.align 4
boot_message:
    .asciz "Envy NuKernel ARM64\r\nQEMU virt boot successful; running at EL1.\r\n"
.size _start, . - _start
