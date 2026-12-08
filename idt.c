
#include "idt.h"

extern void isr0(void);
extern void isr1(void);
extern void isr2(void);
extern void isr3(void);
extern void isr4(void);
extern void isr5(void);
extern void isr6(void);
extern void isr7(void);
extern void isr8(void);
extern void isr9(void);
extern void isr10(void);
extern void isr11(void);
extern void isr12(void);
extern void isr13(void);
extern void isr14(void);
extern void isr15(void);
extern void isr16(void);
extern void isr17(void);
extern void isr18(void);
extern void isr19(void);
extern void isr20(void);
extern void isr21(void);
extern void isr22(void);
extern void isr23(void);
extern void isr24(void);
extern void isr25(void);
extern void isr26(void);
extern void isr27(void);
extern void isr28(void);
extern void isr29(void);
extern void isr30(void);
extern void isr31(void);

extern void irq0_handler(void);
extern void keyboard_handler(void);
extern void software_interrupt_handler(void);

static struct IDTEntry idt[IDT_ENTRIES];
static struct IDTPointer idt_pointer;

static int idt_loaded = 0;

static void (*exception_stubs[32])(void) =
{
    isr0, isr1, isr2, isr3,
    isr4, isr5, isr6, isr7,
    isr8, isr9, isr10, isr11,
    isr12, isr13, isr14, isr15,
    isr16, isr17, isr18, isr19,
    isr20, isr21, isr22, isr23,
    isr24, isr25, isr26, isr27,
    isr28, isr29, isr30, isr31
};

void idt_set_gate(
    int number,
    unsigned int address,
    unsigned short selector,
    unsigned char flags
)
{
    if (number < 0 || number >= IDT_ENTRIES)
        return;

    idt[number].offset_low = address & 0xFFFF;
    idt[number].selector = selector;
    idt[number].zero = 0;
    idt[number].type_attributes = flags;
    idt[number].offset_high = (address >> 16) & 0xFFFF;
}

void idt_init(void)
{
    int i;

    for (i = 0; i < IDT_ENTRIES; i++)
    {
        idt_set_gate(i, 0, 0, 0);
    }

    /* CPU exception handlers: vectors 0-31 */
    for (i = 0; i < 32; i++)
    {
        idt_set_gate(
            i,
            (unsigned int)exception_stubs[i],
            0x08,
            0x8E
        );
    }

    /* Hardware timer IRQ0 */
    idt_set_gate(
        32,
        (unsigned int)irq0_handler,
        0x08,
        0x8E
    );

    /* Hardware keyboard IRQ1 */
    idt_set_gate(
        33,
        (unsigned int)keyboard_handler,
        0x08,
        0x8E
    );

    /* Software interrupt */
    idt_set_gate(
        48,
        (unsigned int)software_interrupt_handler,
        0x08,
        0x8E
    );

    idt_pointer.limit = sizeof(idt) - 1;
    idt_pointer.base = (unsigned int)&idt;

    __asm__ volatile (
        "lidt %0"
        :
        : "m"(idt_pointer)
    );

    idt_loaded = 1;
}

int idt_is_loaded(void)
{
    return idt_loaded;
}

int idt_entry_present(int number)
{
    if (number < 0 || number >= IDT_ENTRIES)
        return 0;

    return (idt[number].type_attributes & 0x80) != 0;
}

/* Fatal exception handler */

extern void print(char *text);
extern void print_number(int number);

void exception_handler(
    unsigned int vector,
    unsigned int error
)
{
    __asm__ volatile ("cli");

    print("\n\nKERNEL EXCEPTION!\n");
    print("Interrupt Vector: ");
    print_number(vector);

    print("\nError Code: ");
    print_number(error);

    print("\nSystem halted.\n");

    while (1)
    {
        __asm__ volatile ("hlt");
    }
}

/* Software interrupt test */

volatile unsigned int software_interrupt_count = 0;

void software_interrupt_handler_main(void)
{
    software_interrupt_count++;
}
