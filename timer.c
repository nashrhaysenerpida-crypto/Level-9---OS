
#include "timer.h"
#include "pic.h"

extern void outb(unsigned short port, unsigned char value);

#define PIT_COMMAND  0x43
#define PIT_CHANNEL0 0x40

#define PIT_BASE_FREQUENCY 1193180

volatile unsigned int timer_ticks = 0;

static unsigned int timer_frequency = 0;

void timer_init(unsigned int frequency)
{
    unsigned short divisor;

    if (frequency == 0)
        return;

    if (frequency > PIT_BASE_FREQUENCY)
        frequency = PIT_BASE_FREQUENCY;

    divisor = PIT_BASE_FREQUENCY / frequency;

    outb(PIT_COMMAND, 0x36);

    outb(
        PIT_CHANNEL0,
        divisor & 0xFF
    );

    outb(
        PIT_CHANNEL0,
        (divisor >> 8) & 0xFF
    );

    timer_ticks = 0;
    timer_frequency = frequency;
}

void timer_handler_main(void)
{
    timer_ticks++;

    /* Send EOI exactly once */
    pic_send_eoi(0);
}

unsigned int timer_get_ticks(void)
{
    return timer_ticks;
}

unsigned int timer_get_frequency(void)
{
    return timer_frequency;
}

/*
 * Wait for `milliseconds` using the PIT tick counter.
 * hlt wakes up on every timer interrupt, so the CPU is not spinning.
 * If interrupts are disabled the tick counter can never advance, so
 * return immediately instead of hanging the machine.
 */
void timer_sleep_ms(unsigned int milliseconds)
{
    unsigned int flags;
    unsigned int target;

    __asm__ volatile ("pushf; pop %0" : "=r"(flags));

    if (!(flags & 0x200) || timer_frequency == 0)
        return;

    target = timer_ticks +
             (milliseconds * timer_frequency + 999) / 1000;

    while (timer_ticks < target)
    {
        __asm__ volatile ("hlt");
    }
}
