#include "serial.h"

extern unsigned char inb(unsigned short port);
extern void outb(unsigned short port, unsigned char value);

#define COM1 0x3F8

#define SERIAL_DATA       (COM1 + 0)
#define SERIAL_INTERRUPT  (COM1 + 1)
#define SERIAL_FIFO       (COM1 + 2)
#define SERIAL_LINE       (COM1 + 3)
#define SERIAL_MODEM      (COM1 + 4)
#define SERIAL_STATUS    (COM1 + 5)

static int serial_initialized = 0;

void serial_init(void)
{
    /* Disable serial interrupts */
    outb(SERIAL_INTERRUPT, 0x00);

    /* Enable DLAB */
    outb(SERIAL_LINE, 0x80);

    /* Set divisor to 3 (38400 baud) */
    outb(SERIAL_DATA, 0x03);
    outb(SERIAL_INTERRUPT, 0x00);

    /* 8 bits, no parity, one stop bit */
    outb(SERIAL_LINE, 0x03);

    /* Enable FIFO */
    outb(SERIAL_FIFO, 0xC7);

    /* Enable modem control signals */
    outb(SERIAL_MODEM, 0x0B);

    serial_initialized = 1;
}

int serial_received(void)
{
    return (inb(SERIAL_STATUS) & 1);
}

char serial_read(void)
{
    while (!serial_received())
    {
    }

    return inb(SERIAL_DATA);
}

int serial_transmit_empty(void)
{
    return (inb(SERIAL_STATUS) & 0x20);
}

void serial_write_char(char character)
{
    if (!serial_initialized)
        return;

    while (!serial_transmit_empty())
    {
    }

    outb(SERIAL_DATA, character);
}

void serial_write(char *text)
{
    if (text == 0)
        return;

    while (*text)
    {
        serial_write_char(*text);
        text++;
    }
}

int serial_loopback_test(void)
{
    unsigned char received;
    unsigned int timeout = 1000000;

    if (!serial_initialized)
        return 0;

    /* Enable internal UART loopback */
    outb(SERIAL_MODEM, 0x1E);

    /* Send test character */
    outb(SERIAL_DATA, 'U');

    while (timeout > 0)
    {
        if (inb(SERIAL_STATUS) & 1)
            break;

        timeout--;
    }

    if (timeout == 0)
    {
        outb(SERIAL_MODEM, 0x0B);
        return 0;
    }

    received = inb(SERIAL_DATA);

    /* Restore normal UART operation */
    outb(SERIAL_MODEM, 0x0B);

    return received == 'U';
}

int serial_is_initialized(void)
{
    return serial_initialized;
}