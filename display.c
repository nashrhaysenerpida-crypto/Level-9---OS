
#include "display.h"

extern void clear_screen(void);
extern void print(char *text);

void display_init(void)
{
    clear_screen();
}

void display_clear(void)
{
    clear_screen();
}

void display_write(char *text)
{
    if (text != 0)
    {
        print(text);
    }
}

void display_test(void)
{
    print("\nDisplay Driver Test\n");
    print("-------------------\n");
    print("VGA Text Mode: 80 x 25\n");
    print("Video Memory: 0xB8000\n");
    print("Display Driver: Operational\n");
}
