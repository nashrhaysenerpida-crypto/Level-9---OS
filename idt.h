
#ifndef IDT_H
#define IDT_H

#define IDT_ENTRIES 256

struct IDTEntry
{
    unsigned short offset_low;
    unsigned short selector;
    unsigned char zero;
    unsigned char type_attributes;
    unsigned short offset_high;
} __attribute__((packed));

struct IDTPointer
{
    unsigned short limit;
    unsigned int base;
} __attribute__((packed));

void idt_init(void);
void idt_set_gate(
    int number,
    unsigned int address,
    unsigned short selector,
    unsigned char flags
);

int idt_is_loaded(void);
int idt_entry_present(int number);

void exception_handler(
    unsigned int vector,
    unsigned int error
);

void software_interrupt_handler_main(void);

#endif
