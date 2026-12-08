bits 32

global keyboard_handler
extern keyboard_handler_main

section .text

keyboard_handler:
    cld
    pusha

    call keyboard_handler_main

    popa
    iretd

section .note.GNU-stack noalloc noexec nowrite progbits
