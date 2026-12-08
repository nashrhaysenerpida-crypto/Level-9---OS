
#include "keyboard.h"

volatile unsigned int keyboard_interrupt_count = 0;

void keyboard_init(void)
{
    keyboard_interrupt_count = 0;
}

void keyboard_record_interrupt(void)
{
    keyboard_interrupt_count++;
}

unsigned int keyboard_get_interrupt_count(void)
{
    return keyboard_interrupt_count;
}
