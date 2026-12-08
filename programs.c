#include "programs.h"
#include "syscall.h"
#include "timer.h"

extern void print_number(int number);
extern void set_text_color(unsigned char color);
extern void process_list(void);

/* ---- tiny user-space helpers: everything goes through write() ---- */

static void out(char *text)
{
    syscall_write(text);
}

static void out_number(int value)
{
    char digits[12];
    int i = 0;
    int negative = 0;

    if (value == 0)
    {
        out("0");
        return;
    }

    if (value < 0)
    {
        negative = 1;
        value = -value;
    }

    while (value > 0 && i < 11)
    {
        digits[i++] = (char)('0' + (value % 10));
        value /= 10;
    }

    if (negative)
        out("-");

    while (i > 0)
    {
        char one[2];

        one[0] = digits[--i];
        one[1] = '\0';

        out(one);
    }
}


/* ==================================================
 * PROGRAM 1: hello
 * ================================================== */

static void program_hello(void)
{
    set_text_color(0x0A);
    out("  [hello] >>> NEW PROGRAM IMAGE IS RUNNING <<<\n");
    set_text_color(0x07);

    out("  [hello] my PID is ");
    out_number(syscall_getpid());
    out(" (same PID as before exec)\n");

    out("  [hello] the process table now shows my new name:\n");
    process_list();

    out("  [hello] finished, returning -> exit(0) is called for me\n");
}


/* ==================================================
 * PROGRAM 2: counter
 * ================================================== */

static void program_counter(void)
{
    int i;

    set_text_color(0x0A);
    out("  [counter] >>> NEW PROGRAM IMAGE IS RUNNING <<<\n");
    set_text_color(0x07);

    for (i = 1; i <= 5; i++)
    {
        out("  [counter] tick ");
        out_number(i);
        out(" of 5\n");

        timer_sleep_ms(350);
    }

    out("  [counter] done\n");
}


/* ==================================================
 * PROGRAM 3: memtest  (malloc + free from a fresh program)
 * ================================================== */

static void program_memtest(void)
{
    char *block;
    int ok;
    int i;

    set_text_color(0x0A);
    out("  [memtest] >>> NEW PROGRAM IMAGE IS RUNNING <<<\n");
    set_text_color(0x07);

    block = (char *)syscall_malloc(64);

    if (block == 0)
    {
        out("  [memtest] malloc FAILED\n");
        return;
    }

    for (i = 0; i < 63; i++)
        block[i] = (char)('A' + (i % 26));

    block[63] = '\0';

    ok = 1;

    for (i = 0; i < 63; i++)
    {
        if (block[i] != (char)('A' + (i % 26)))
            ok = 0;
    }

    out("  [memtest] wrote 63 letters into malloc'd memory: ");
    out(ok ? "verified OK\n" : "CORRUPTED\n");

    out("  [memtest] free() -> ");
    out_number(syscall_free(block));
    out("\n");
}


/* ==================================================
 * PROGRAM TABLE
 * ================================================== */

static struct Program program_table[] =
{
    { "hello",   program_hello,   "prints a message, shows its PID and name" },
    { "counter", program_counter, "counts 1..5 with a delay between ticks"   },
    { "memtest", program_memtest, "mallocs, fills, verifies and frees memory" }
};

#define PROGRAM_TOTAL ((int)(sizeof(program_table) / sizeof(program_table[0])))

static int names_equal(char *a, char *b)
{
    int i = 0;

    while (a[i] != '\0' && b[i] != '\0')
    {
        if (a[i] != b[i])
            return 0;

        i++;
    }

    return a[i] == '\0' && b[i] == '\0';
}

struct Program *program_find(char *name)
{
    int i;

    for (i = 0; i < PROGRAM_TOTAL; i++)
    {
        if (names_equal(program_table[i].name, name))
            return &program_table[i];
    }

    return 0;
}

int program_count(void)
{
    return PROGRAM_TOTAL;
}

struct Program *program_at(int index)
{
    if (index < 0 || index >= PROGRAM_TOTAL)
        return 0;

    return &program_table[index];
}
