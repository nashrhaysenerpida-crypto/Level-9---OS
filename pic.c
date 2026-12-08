
#include "pic.h"

extern unsigned char inb(unsigned short port);
extern void outb(unsigned short port, unsigned char value);

#define PIC1_COMMAND 0x20
#define PIC1_DATA    0x21
#define PIC2_COMMAND 0xA0
#define PIC2_DATA    0xA1

#define PIC_EOI      0x20

static void io_wait(void)
{
    outb(0x80, 0);
}

void pic_remap(void)
{
    unsigned char mask1;
    unsigned char mask2;

    mask1 = inb(PIC1_DATA);
    mask2 = inb(PIC2_DATA);

    /* Temporarily mask all interrupts */
    outb(PIC1_DATA, 0xFF);
    outb(PIC2_DATA, 0xFF);

    outb(PIC1_COMMAND, 0x11);
    io_wait();

    outb(PIC2_COMMAND, 0x11);
    io_wait();

    /* Master PIC starts at vector 32 */
    outb(PIC1_DATA, 0x20);
    io_wait();

    /* Slave PIC starts at vector 40 */
    outb(PIC2_DATA, 0x28);
    io_wait();

    outb(PIC1_DATA, 0x04);
    io_wait();

    outb(PIC2_DATA, 0x02);
    io_wait();

    outb(PIC1_DATA, 0x01);
    io_wait();

    outb(PIC2_DATA, 0x01);
    io_wait();

    (void)mask1;
    (void)mask2;

    /*
       Enable:
       IRQ0 = Timer
       IRQ1 = Keyboard

       Disable remaining IRQs.
    */

    outb(PIC1_DATA, 0xFC);
    outb(PIC2_DATA, 0xFF);
}

void pic_send_eoi(unsigned char irq)
{
    if (irq >= 8)
        outb(PIC2_COMMAND, PIC_EOI);

    outb(PIC1_COMMAND, PIC_EOI);
}

void pic_unmask_irq(unsigned char irq)
{
    unsigned short port;
    unsigned char value;

    if (irq >= 16)
        return;

    if (irq < 8)
        port = PIC1_DATA;
    else
    {
        port = PIC2_DATA;
        irq -= 8;
    }

    value = inb(port);
    value &= ~(1 << irq);

    outb(port, value);
}

void pic_mask_irq(unsigned char irq)
{
    unsigned short port;
    unsigned char value;

    if (irq >= 16)
        return;

    if (irq < 8)
        port = PIC1_DATA;
    else
    {
        port = PIC2_DATA;
        irq -= 8;
    }

    value = inb(port);
    value |= (1 << irq);

    outb(port, value);
}
