
#ifndef KEYBOARD_H
#define KEYBOARD_H

void keyboard_init(void);
void keyboard_record_interrupt(void);

unsigned int keyboard_get_interrupt_count(void);

#endif
