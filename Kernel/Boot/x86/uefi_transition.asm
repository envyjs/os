bits 64
section .rdata
global uefi_transition_blob_start
global uefi_transition_blob_end

; Run from an EFI_LOADER_CODE page, switch to an identity map, then enter
; the kernel's existing 32-bit protected-mode entry point.
uefi_transition_blob_start:
    cli
    mov [0x100e7000], ecx             ; preserve the 32-bit kernel entry
    lea rax, [rel transition_gdt]
    mov [rel transition_gdt_pointer+2], rax
    lgdt [rel transition_gdt_pointer]

    ; Build a 4 GiB identity map using 2 MiB pages. The kernel uses physical
    ; addresses directly and must not inherit firmware virtual mappings.
    mov rdi, 0x100e8000
    xor eax, eax
    mov ecx, (5*4096)/8
    rep stosq
    mov qword [0x100e8000], 0x100e9003 ; PML4[0] -> PDPT
    mov qword [0x100e9000], 0x100ea003
    mov qword [0x100e9008], 0x100eb003
    mov qword [0x100e9010], 0x100ec003
    mov qword [0x100e9018], 0x100ed003
    mov rdi, 0x100ea000
    mov rax, 0x83                      ; present, writable, 2 MiB page
    mov ecx, 2048
.map_pages:
    mov [rdi], rax
    add rax, 0x200000
    add rdi, 8
    loop .map_pages

    mov rsp, 0x100ef000
    mov rax, cr4
    or rax, 0x20                       ; PAE (already required in long mode)
    mov cr4, rax
    mov rax, 0x100e8000
    mov cr3, rax

    ; Transfer to the 32-bit compatibility descriptor while paging is on.
    lea rax, [rel transition_compat]
    push rax
    push qword 0x08
    retfq

bits 32
transition_compat:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x100ef000
    mov esi, [0x100e7000]

    ; Leaving paging from compatibility mode drops IA-32e mode; then clear
    ; EFER.LME before jumping into the legacy 32-bit kernel.
    mov eax, cr0
    and eax, 0x7fffffff
    mov cr0, eax
    mov ecx, 0xc0000080
    rdmsr
    and eax, 0xfffffeff
    wrmsr
    fninit
    cld
    jmp esi

align 8
transition_gdt:
    dq 0
    dq 0x00cf9a000000ffff
    dq 0x00cf92000000ffff
transition_gdt_end:
transition_gdt_pointer:
    dw transition_gdt_end-transition_gdt-1
    dq 0
uefi_transition_blob_end:
