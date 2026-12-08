; ==================================================
; MiniOS Level 9 - Boot Sector
;
; FIXES vs. the Level 8/9 original:
;   1. The kernel used to be loaded at 0x1000. The boot sector itself
;      lives at 0x7C00, so a kernel bigger than 27,648 bytes (54
;      sectors) OVERWROTE THE BOOTLOADER WHILE IT WAS STILL RUNNING.
;      The Level 9 kernel (28,992 bytes) crossed that limit, so the
;      machine froze at "Booting from Hard Disk...".
;      -> The kernel is now loaded at 0x10000 (segment 0x1000).
;   2. The sector count was hard-coded (57) and disagreed with
;      build.sh ("64").  build.sh now passes the real count with
;      -DKERNEL_SECTORS=<n>.
;   3. The "Disk error!" message was never visible because BX
;      (page/colour for INT 10h) still held 0x7C00.
; ==================================================

bits 16
org 0x7C00

%ifndef KERNEL_SECTORS
    %define KERNEL_SECTORS 120
%endif

KERNEL_SEGMENT equ 0x1000          ; 0x1000:0000 = physical 0x10000
KERNEL_ADDRESS equ 0x10000

start:
    cli

    ; Set up segments
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00

    ; Save BIOS boot drive
    mov [boot_drive], dl

    ; Get disk geometry
    mov ah, 0x08
    mov dl, [boot_drive]
    int 0x13
    jc disk_error

    ; Save sectors per track and maximum head
    and cl, 0x3F
    mov [sectors_per_track], cl
    mov [max_head], dh

    ; Initialize disk loading variables
    mov byte [current_cylinder], 0
    mov byte [current_head], 0
    mov byte [current_sector], 2

    mov word [load_segment], KERNEL_SEGMENT
    mov word [sectors_remaining], KERNEL_SECTORS

; ==============================================
; LOAD KERNEL ONE SECTOR AT A TIME
; (ES advances by 0x20 paragraphs = 512 bytes per sector,
;  so there is never a 64 KB DMA-boundary problem)
; ==============================================

read_loop:

    mov ax, [load_segment]
    mov es, ax
    xor bx, bx

    ; Read one sector
    mov ah, 0x02
    mov al, 1

    mov ch, [current_cylinder]
    mov cl, [current_sector]
    mov dh, [current_head]
    mov dl, [boot_drive]

    int 0x13
    jc disk_error

    ; Advance destination by 512 bytes
    add word [load_segment], 0x20

    ; Decrease remaining sectors
    dec word [sectors_remaining]
    jz kernel_loaded

    ; ==========================================
    ; ADVANCE CHS ADDRESS
    ; ==========================================

    mov al, [current_sector]
    cmp al, [sectors_per_track]
    jb advance_sector

    ; Move to next head
    mov byte [current_sector], 1

    mov al, [current_head]
    cmp al, [max_head]
    jb advance_head

    ; Move to next cylinder
    mov byte [current_head], 0
    inc byte [current_cylinder]
    jmp read_loop

advance_head:
    inc byte [current_head]
    jmp read_loop

advance_sector:
    inc byte [current_sector]
    jmp read_loop

; ==============================================
; KERNEL LOADED
; ==============================================

kernel_loaded:

    ; Enable A20
    in al, 0x92
    or al, 2
    out 0x92, al

    ; Load Global Descriptor Table
    lgdt [gdt_descriptor]

    ; Switch to Protected Mode
    mov eax, cr0
    or eax, 1
    mov cr0, eax

    ; Far jump to 32-bit Protected Mode
    jmp CODE_SEG:protected_mode

; ==============================================
; DISK ERROR
; ==============================================

disk_error:
    mov si, error_message

print_error:
    xor bx, bx              ; page 0, so the text is actually visible
    lodsb
    cmp al, 0
    je halt

    mov ah, 0x0E
    int 0x10
    jmp print_error

; ==============================================
; HALT
; ==============================================

halt:
    cli
    hlt
    jmp halt

; ==============================================
; 32-BIT PROTECTED MODE
; ==============================================

bits 32

protected_mode:

    ; Load data segment
    mov ax, DATA_SEG
    mov ds, ax
    mov es, ax
    mov ss, ax

    ; Set up stack
    mov esp, 0x90000

    ; Start kernel at 0x10000
    call KERNEL_ADDRESS

    ; If kernel returns, halt
    cli
    hlt
    jmp halt

; ==============================================
; GLOBAL DESCRIPTOR TABLE
; ==============================================

gdt_start:

gdt_null:
    dq 0

gdt_code:
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 10011010b
    db 11001111b
    db 0x00

gdt_data:
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 10010010b
    db 11001111b
    db 0x00

gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

CODE_SEG equ gdt_code - gdt_start
DATA_SEG equ gdt_data - gdt_start

; ==============================================
; VARIABLES
; ==============================================

boot_drive db 0

sectors_per_track db 0
max_head db 0

current_cylinder db 0
current_head db 0
current_sector db 2

load_segment dw KERNEL_SEGMENT
sectors_remaining dw KERNEL_SECTORS

error_message db "Disk error!", 0

; ==============================================
; BOOT SECTOR PADDING
; ==============================================

times 510-($-$$) db 0
dw 0xAA55
