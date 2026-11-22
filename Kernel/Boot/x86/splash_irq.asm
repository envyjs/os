bits 32
section .text
global boot_splash_irq_stub
global boot_keyboard_irq_stub
extern boot_timer_irq
extern boot_keyboard_irq

boot_splash_irq_stub:
    pushad
    cld
    call boot_timer_irq
    mov al, 0x20
    out 0x20, al
    popad
    iretd

boot_keyboard_irq_stub:
    pushad
    cld
    call boot_keyboard_irq
    mov al, 0x20
    out 0x20, al
    popad
    iretd
