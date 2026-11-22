bits 32
section .entry
global payload_start
global initrd_start, initrd_end
extern boot_main, __bss_start, __bss_end
payload_start:
    ; ES5 Number and Math operations use the x87 FPU.
    fninit
    cld
    mov edi, __bss_start
    mov ecx, __bss_end
    sub ecx, edi
    mov edx, ecx
    shr ecx, 2
    xor eax, eax
    rep stosd
    and edx, 3
    mov ecx, edx
    rep stosb
    and esp, -16
    call boot_main
.halt:
    cli
    hlt
    jmp .halt

section .initrd
initrd_start:
    incbin INITRD
initrd_end:
