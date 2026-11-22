global panic_font_start
global panic_font_end

section .rodata
panic_font_start:
    incbin "../../../Assets/fonts/ReadexPanic.bin"
panic_font_end:
