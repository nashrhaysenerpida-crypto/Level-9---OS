
bits 32

global isr0
global isr1
global isr2
global isr3
global isr4
global isr5
global isr6
global isr7
global isr8
global isr9
global isr10
global isr11
global isr12
global isr13
global isr14
global isr15
global isr16
global isr17
global isr18
global isr19
global isr20
global isr21
global isr22
global isr23
global isr24
global isr25
global isr26
global isr27
global isr28
global isr29
global isr30
global isr31

global irq0_handler
global software_interrupt_handler
global switch_context
global fork_child_return
global exec_jump

extern exception_handler
extern timer_handler_main
extern syscall_interrupt_handler_main
extern exec_trampoline

section .text

; Exceptions without CPU error codes

%macro ISR_NO_ERROR 1
isr%1:
    push dword 0
    push dword %1
    jmp exception_common
%endmacro

; Exceptions with CPU error codes

%macro ISR_ERROR 1
isr%1:
    push dword %1
    jmp exception_common
%endmacro

ISR_NO_ERROR 0
ISR_NO_ERROR 1
ISR_NO_ERROR 2
ISR_NO_ERROR 3
ISR_NO_ERROR 4
ISR_NO_ERROR 5
ISR_NO_ERROR 6
ISR_NO_ERROR 7

ISR_ERROR 8

ISR_NO_ERROR 9

ISR_ERROR 10
ISR_ERROR 11
ISR_ERROR 12
ISR_ERROR 13
ISR_ERROR 14

ISR_NO_ERROR 15
ISR_NO_ERROR 16

ISR_ERROR 17

ISR_NO_ERROR 18
ISR_NO_ERROR 19
ISR_NO_ERROR 20

ISR_ERROR 21

ISR_NO_ERROR 22
ISR_NO_ERROR 23
ISR_NO_ERROR 24
ISR_NO_ERROR 25
ISR_NO_ERROR 26
ISR_NO_ERROR 27
ISR_NO_ERROR 28

ISR_ERROR 29
ISR_ERROR 30

ISR_NO_ERROR 31

exception_common:
    cli
    cld
    pusha

    mov eax, [esp + 36]
    mov edx, [esp + 32]

    push eax
    push edx

    call exception_handler

    add esp, 8

    popa
    add esp, 8
    iretd

; Timer IRQ0

irq0_handler:
    cld
    pusha

    call timer_handler_main

    popa
    iretd

; Software interrupt 0x30  (system calls)
;
; Stack layout seen by the C handler (pusha order):
;   [esp] -> edi esi ebp esp ebx edx ecx eax  (struct SyscallRegisters)

software_interrupt_handler:
    cld
    pusha

    ; Pass the saved register structure to C.
    push esp
    call syscall_interrupt_handler_main
    add esp, 4

    popa
    iretd


; ==================================================
; LEVEL 9: PROCESS SUPPORT
; ==================================================

; void switch_context(unsigned int *save_esp, unsigned int new_esp)
;
; Saves the callee-saved registers on the OLD stack, stores the old ESP
; in *save_esp, loads the NEW stack and restores its registers.  The
; final RET returns into whatever the new process was doing when it
; was switched away (or into fork_child_return for a brand-new child).

switch_context:
    mov eax, [esp + 4]
    mov edx, [esp + 8]

    push ebp
    push ebx
    push esi
    push edi

    mov [eax], esp
    mov esp, edx

    pop edi
    pop esi
    pop ebx
    pop ebp

    ret

; First instruction a freshly forked child executes.  The child's stack
; was built to look exactly like a parent that is returning from the
; int 0x30 handler, so we simply finish the same way: popa + iretd.
; (The copied EAX is 0, so fork() returns 0 in the child.)

fork_child_return:
    popa
    iretd

; void exec_jump(void (*entry)(void), unsigned int stack_top)
;
; Throws away the current stack and starts a new program image on a
; clean one.  Never returns.

exec_jump:
    mov eax, [esp + 4]
    mov edx, [esp + 8]

    mov esp, edx
    xor ebp, ebp

    push eax
    cld
    sti
    call exec_trampoline

.hang:
    cli
    hlt
    jmp .hang

section .note.GNU-stack noalloc noexec nowrite progbits
