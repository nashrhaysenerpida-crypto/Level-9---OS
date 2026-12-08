
#ifndef SERIAL_H
#define SERIAL_H

void serial_init(void);
int serial_received(void);
char serial_read(void);
int serial_transmit_empty(void);
void serial_write_char(char character);
void serial_write(char *text);
int serial_loopback_test(void);
int serial_is_initialized(void);

#endif
