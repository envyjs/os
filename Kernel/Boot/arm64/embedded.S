.section .rdata,"dr"
.global kernel_initrd_start
.global kernel_initrd_end
kernel_initrd_start:
    .incbin "../../../Build/Boot/arm64/initrd.cpio"
kernel_initrd_end:
.global bootlogo_start
.global bootlogo_end
bootlogo_start:
    .incbin "../../../Kernel/Assets/bootlogo.png"
bootlogo_end:
.global panic_font_start
.global panic_font_end
panic_font_start:
    .incbin "../../../Assets/fonts/ReadexPanic.bin"
panic_font_end:
