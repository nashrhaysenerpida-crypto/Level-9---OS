
#ifndef TIMER_H
#define TIMER_H

void timer_init(unsigned int frequency);
void timer_handler_main(void);

unsigned int timer_get_ticks(void);
unsigned int timer_get_frequency(void);

/* Sleep using the PIT (interrupts must be enabled). */
void timer_sleep_ms(unsigned int milliseconds);

#endif
