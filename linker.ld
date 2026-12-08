/*
 * MiniOS Level 9 linker script
 *
 * The kernel is loaded at 0x10000 (NOT 0x1000): the boot sector at
 * 0x7C00 would otherwise be overwritten by any kernel > 27 KB.
 * .bss lives at 0x40000, which leaves 192 KB for code + data.
 */
ENTRY(_start)

SECTIONS
{
    . = 0x10000;

    .text :
    {
        KEEP(*(.text))
        KEEP(*(.text.*))
    }

    .rodata :
    {
        *(.rodata)
        *(.rodata.*)
    }

    .data :
    {
        *(.data)
        *(.data.*)
    }

    .bss 0x40000 :
    {
        __bss_start = .;
        *(COMMON)
        *(.bss)
        *(.bss.*)
        __bss_end = .;
    }
}
