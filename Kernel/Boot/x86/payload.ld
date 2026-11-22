OUTPUT_FORMAT(elf32-i386)
ENTRY(payload_start)
SECTIONS {
    . = 0x100000;
    .entry : { *(.entry) }
    .text : { *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    ASSERT(. <= 0x1bf000, "Boot code exceeds stage-two memory budget")
    .initrd : ALIGN(16) { *(.initrd) }
    . = ALIGN(16);
    .noinit (NOLOAD) : { *(.bss.noinit) }
    __bss_start = .;
    .bss (NOLOAD) : { *(.bss*) *(COMMON) }
    __bss_end = .;
    .noinit (NOLOAD) : { *(.noinit*) }
    __image_end = .;
    ASSERT(__image_end <= 0x3fa00000, "Boot image exceeds 1 GiB physical address budget")
    /DISCARD/ : { *(.comment) *(.eh_frame*) *(.note*) }
}
