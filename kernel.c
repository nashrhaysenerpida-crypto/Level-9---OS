
// ==================================================
// MiniOS Level 9
// System Calls
// Preserves Level 6, 7 and 8 functionality
// ==================================================

#include "process.h"
#include "memory.h"
#include "scheduler.h"
#include "filesystem.h"

#include "idt.h"
#include "pic.h"
#include "timer.h"
#include "keyboard.h"
#include "display.h"
#include "disk.h"
#include "serial.h"
#include "syscall.h"
#include "programs.h"
#include "syscall_demo.h"


// ==================================================
// VGA VIDEO MEMORY
// ==================================================

#define VIDEO_MEMORY 0xB8000
#define SCREEN_WIDTH 80
#define SCREEN_HEIGHT 25

volatile unsigned char *video_memory =
    (volatile unsigned char*)VIDEO_MEMORY;

int cursor_row = 0;
int cursor_column = 0;

// ==================================================
// SCREEN SCROLLBACK HISTORY
// ==================================================

#define HISTORY_LINES 200

char screen_history[HISTORY_LINES][SCREEN_WIDTH];

// One VGA attribute byte per character cell (colour support).
unsigned char screen_color[HISTORY_LINES][SCREEN_WIDTH];

// Colour used by print()/print_char().  0x07 = light grey on black.
unsigned char current_color = 0x07;

int history_line_count = 1;
int scroll_offset = 0;


// ==================================================
// KEYBOARD
// ==================================================

#define KEYBOARD_DATA_PORT 0x60


// ==================================================
// EXTERNAL INTERRUPT COUNTER
// ==================================================

extern volatile unsigned int software_interrupt_count;


// ==================================================
// PORT INPUT
// ==================================================

unsigned char inb(unsigned short port)
{
    unsigned char result;

    __asm__ volatile (
        "inb %1, %0"
        : "=a"(result)
        : "Nd"(port)
    );

    return result;
}


// ==================================================
// PORT OUTPUT
// ==================================================

void outb(unsigned short port, unsigned char value)
{
    __asm__ volatile (
        "outb %0, %1"
        :
        : "a"(value), "Nd"(port)
    );
}


// ==================================================
// UPDATE HARDWARE CURSOR
// ==================================================

void update_cursor(void)
{
    unsigned short position;

    position =
        cursor_row * SCREEN_WIDTH +
        cursor_column;

    outb(0x3D4, 14);
    outb(0x3D5, position >> 8);

    outb(0x3D4, 15);
    outb(0x3D5, position & 0xFF);
}



// ==================================================
// TEXT COLOUR
// ==================================================

void set_text_color(unsigned char color)
{
    current_color = color;
}

unsigned char get_text_color(void)
{
    return current_color;
}


// ==================================================
// RENDER SCREEN HISTORY
// ==================================================

void render_screen(void)
{
    int row;
    int column;
    int start_line;
    int history_index;
    int screen_index;

    start_line = history_line_count - SCREEN_HEIGHT - scroll_offset;

    if (start_line < 0)
    {
        start_line = 0;
    }

    for (row = 0; row < SCREEN_HEIGHT; row++)
    {
        history_index = start_line + row;

        for (column = 0; column < SCREEN_WIDTH; column++)
        {
            screen_index =
                (row * SCREEN_WIDTH + column) * 2;

            if (history_index < history_line_count)
            {
                video_memory[screen_index] =
                    screen_history[history_index][column];

                video_memory[screen_index + 1] =
                    screen_color[history_index][column];
            }
            else
            {
                video_memory[screen_index] = ' ';
                video_memory[screen_index + 1] = 0x07;
            }
        }
    }

    if (scroll_offset == 0)
    {
        cursor_row = history_line_count - 1 - start_line;

        if (cursor_row >= SCREEN_HEIGHT)
        {
            cursor_row = SCREEN_HEIGHT - 1;
        }

        update_cursor();
    }
}


// ==================================================
// SCROLL HISTORY
// direction: -1 = older, 1 = newer
// ==================================================

void scroll_screen(int direction)
{
    int maximum_offset;

    maximum_offset = history_line_count - SCREEN_HEIGHT;

    if (maximum_offset < 0)
    {
        maximum_offset = 0;
    }

    if (direction < 0)
    {
        scroll_offset += 5;

        if (scroll_offset > maximum_offset)
        {
            scroll_offset = maximum_offset;
        }
    }
    else
    {
        scroll_offset -= 5;

        if (scroll_offset < 0)
        {
            scroll_offset = 0;
        }
    }

    render_screen();
}


// ==================================================
// CLEAR SCREEN
// ==================================================

void clear_screen(void)
{
    int row;
    int column;

    for (row = 0; row < HISTORY_LINES; row++)
    {
        for (column = 0; column < SCREEN_WIDTH; column++)
        {
            screen_history[row][column] = ' ';
            screen_color[row][column] = 0x07;
        }
    }

    history_line_count = 1;
    scroll_offset = 0;

    cursor_row = 0;
    cursor_column = 0;

    render_screen();
}


// ==================================================
// NEW LINE
// ==================================================

void new_line(void)
{
    int row;
    int column;

    cursor_column = 0;

    if (history_line_count < HISTORY_LINES)
    {
        history_line_count++;
    }
    else
    {
        // Remove the oldest line when history is full.
        for (row = 1; row < HISTORY_LINES; row++)
        {
            for (column = 0; column < SCREEN_WIDTH; column++)
            {
                screen_history[row - 1][column] =
                    screen_history[row][column];

                screen_color[row - 1][column] =
                    screen_color[row][column];
            }
        }

        for (column = 0; column < SCREEN_WIDTH; column++)
        {
            screen_history[HISTORY_LINES - 1][column] = ' ';
            screen_color[HISTORY_LINES - 1][column] = 0x07;
        }
    }

    // Preserve the current historical view while
    // new output continues to arrive.
    if (scroll_offset > 0)
    {
        scroll_offset++;

        if (scroll_offset > HISTORY_LINES - SCREEN_HEIGHT)
        {
            scroll_offset = HISTORY_LINES - SCREEN_HEIGHT;
        }
    }

    render_screen();
}


// ==================================================
// PRINT CHARACTER
// ==================================================

void print_char(char character)
{
    int current_line;

    current_line = history_line_count - 1;

    if (character == '\n')
    {
        new_line();
        return;
    }

    if (character == '\b')
    {
        if (cursor_column > 0)
        {
            cursor_column--;

            screen_history[current_line][cursor_column] = ' ';
            screen_color[current_line][cursor_column] = 0x07;
        }

        render_screen();
        return;
    }

    screen_history[current_line][cursor_column] = character;
    screen_color[current_line][cursor_column] = current_color;

    cursor_column++;

    if (cursor_column >= SCREEN_WIDTH)
    {
        new_line();
    }
    else
    {
        render_screen();
    }
}



// ==================================================
// PRINT STRING
// ==================================================

void print(char *text)
{
    while (*text)
    {
        print_char(*text);
        text++;
    }
}


// ==================================================
// PRINT NUMBER
// ==================================================

void print_number(int number)
{
    char buffer[12];
    int i = 0;

    if (number == 0)
    {
        print_char('0');
        return;
    }

    if (number < 0)
    {
        print_char('-');
        number = -number;
    }

    while (number > 0)
    {
        buffer[i] = '0' + (number % 10);
        number /= 10;
        i++;
    }

    while (i > 0)
    {
        i--;
        print_char(buffer[i]);
    }
}


// ==================================================
// KEYBOARD MAP
// ==================================================

char keyboard_map[128] =
{
    0, 27,

    '1','2','3','4','5',
    '6','7','8','9','0',

    '-','=',
    '\b',
    '\t',

    'q','w','e','r','t',
    'y','u','i','o','p',

    '[',']',
    '\n',

    0,

    'a','s','d','f','g',
    'h','j','k','l',

    ';','\'','`',

    0,
    '\\',

    'z','x','c','v','b',
    'n','m',

    ',','.','/',

    0,
    '*',

    0,
    ' '
};


// ==================================================
// SHELL INPUT BUFFER
// ==================================================

#define INPUT_SIZE 128

char input_buffer[INPUT_SIZE];
int input_length = 0;

/*
 * Shell command coordination.
 * The keyboard interrupt sets command_pending.
 * The main kernel loop executes the command.
 */
volatile int command_pending = 0;
volatile int command_running = 0;

// Tracks extended keyboard scancodes (Page Up/Page Down).
volatile int keyboard_extended = 0;


// ==================================================
// STRING FUNCTIONS
// ==================================================

int string_equals(char *a, char *b)
{
    int i = 0;

    while (a[i] != '\0' && b[i] != '\0')
    {
        if (a[i] != b[i])
        {
            return 0;
        }

        i++;
    }

    return a[i] == '\0' && b[i] == '\0';
}


int string_starts_with(char *text, char *prefix)
{
    int i = 0;

    while (prefix[i] != '\0')
    {
        if (text[i] != prefix[i])
        {
            return 0;
        }

        i++;
    }

    return 1;
}


// ==================================================
// HELP COMMAND
// ==================================================

void command_help(void)
{
    print("\nAvailable commands:\n");

    print("help\n");
    print("clear\n");
    print("echo hello\n");
    print("info\n");
    print("mem\n");
    print("ps\n");

    print("create test\n");
    print("kill <pid>\n");
    print("wait <pid>\n");

    print("schedule list\n");
    print("schedule fcfs\n");
    print("schedule sjf\n");
    print("schedule rr\n");
    print("schedule priority\n");
    print("schedule mlq\n");
    print("schedule mlfq\n");

    print("ls\n");
    print("mkdir <name>\n");
    print("touch <filename>\n");
    print("write <filename> <text>\n");
    print("cat <filename>\n");
    print("rm <filename>\n");
    print("open <filename>\n");
    print("close <filename>\n");
    print("fsinfo\n");

    print("\nLevel 8 Device Commands:\n");

    print("devices\n");
    print("idt\n");
    print("irq\n");
    print("timer\n");
    print("keyboard\n");
    print("display\n");
    print("disk\n");
    print("serial\n");
    print("inttest\n");

    print("\n");
    set_text_color(0x0B);
    print("LEVEL 9 - SYSTEM CALLS\n");
    set_text_color(0x07);
    print("syscalls  - Show the system call table + usage counters\n");
    print("systrace on|off - Show every int 0x30 as it happens\n");
    print("syswrite  - Demo write()\n");
    print("sysread   - Demo read()   (you type, kernel reads)\n");
    print("sysfdtest - Demo open() / close() + file read/write\n");
    print("sysmalloc - Demo malloc() with a live heap map\n");
    print("sysfree   - Demo free(): reuse, merge, error checks\n");
    print("sysfork   - Demo fork()  (parent/child, separate copies)\n");
    print("sysexit   - Demo exit()  (zombie, status, memory reclaimed)\n");
    print("sysexec   - Demo exec()  (process image replaced)\n");
    print("sysdemo   - Run ALL demos in order with a PASS/FAIL report\n");
    print("heap      - Show the heap map\n");

    print("reboot\n");
}


// ==================================================
// INFO COMMAND
// ==================================================

void command_info(void)
{
    print("\nMiniOS v0.9\n");

    print("Architecture: x86 32-bit\n");
    print("Mode: Protected Mode\n");
    print("Shell: MiniOS Shell\n");
    print("Keyboard: Enabled\n");
    print("Memory Manager: Enabled\n");
    print("Process Manager: Enabled\n");
    print("CPU Scheduling: Enabled\n");
    print("File System: Enabled\n");
    print("Interrupt Management: Enabled\n");
    print("Device Management: Enabled\n");
    print("System Calls: Enabled (int 0x30)\n\n");
}


// ==================================================
// MEMORY COMMAND
// ==================================================

void command_mem(void)
{
    unsigned int total;
    unsigned int free;

    total = get_total_frames();
    free = get_free_frames();

    print("\nMemory Manager\n");

    print("Page Size: ");
    print_number(PAGE_SIZE);
    print(" bytes\n");

    print("Total Frames: ");
    print_number(total);
    print("\n");

    print("Free Frames: ");
    print_number(free);
    print("\n");

    print("Kernel Heap: ");
    print_number((int)heap_used_bytes());
    print(" used / ");
    print_number((int)heap_total_bytes());
    print(" bytes (");
    print_number(heap_used_blocks());
    print(" block(s) in use)\n");
}


// ==================================================
// PROCESS LIST COMMAND
// ==================================================

void command_ps(void)
{
    print("\nProcess Table\n");
    process_list();
}


// ==================================================
// CREATE PROCESS COMMAND
// ==================================================

void command_create(char *name)
{
    int pid = process_create(name);

    if (pid > 0)
    {
        print("\nProcess created. PID: ");
        print_number(pid);
        print("\n");
    }
    else
    {
        print("\nFailed to create process.\n");
    }
}


// ==================================================
// KILL PROCESS COMMAND
// ==================================================

void command_kill(char *text)
{
    int pid = 0;
    int i = 0;

    while (text[i] >= '0' && text[i] <= '9')
    {
        pid = pid * 10 + (text[i] - '0');
        i++;
    }

    if (pid > 0)
    {
        int result = process_terminate(pid);

        if (result == -2)
        {
            print("\nCannot kill PID ");
            print_number(pid);
            print(" (the shell / running process is protected).\n");
            return;
        }

        if (result == -1)
        {
            print("\nNo such process. PID: ");
            print_number(pid);
            print("\n");
            return;
        }

        print("\nProcess terminated. PID: ");
        print_number(pid);
        print("\n");
    }
    else
    {
        print("\nInvalid PID.\n");
    }
}


// ==================================================
// WAIT PROCESS COMMAND
// ==================================================

void command_wait(char *text)
{
    int pid = 0;
    int i = 0;

    while (text[i] >= '0' && text[i] <= '9')
    {
        pid = pid * 10 + (text[i] - '0');
        i++;
    }

    if (pid > 0)
    {
        process_set_state(pid, PROCESS_WAITING);

        print("\nProcess is now WAITING. PID: ");
        print_number(pid);
        print("\n");
    }
    else
    {
        print("\nInvalid PID.\n");
    }
}


// ==================================================
// REBOOT COMMAND
// ==================================================

void command_reboot(void)
{
    print("\nRebooting...\n");

    while (inb(0x64) & 0x02)
    {
    }

    outb(0x64, 0xFE);

    while (1)
    {
        __asm__ volatile ("hlt");
    }
}


// ==================================================
// ECHO COMMAND
// ==================================================

void command_echo(char *text)
{
    print("\n");
    print(text);
    print("\n");
}


// ==================================================
// SCHEDULING COMMAND
// ==================================================

void command_schedule(char *algorithm)
{
    if (string_equals(algorithm, "list"))
    {
        schedule_process_list();
    }
    else if (string_equals(algorithm, "fcfs"))
    {
        schedule_process_list();
        schedule_fcfs();
    }
    else if (string_equals(algorithm, "sjf"))
    {
        schedule_process_list();
        schedule_sjf();
    }
    else if (string_equals(algorithm, "rr"))
    {
        schedule_process_list();
        schedule_rr();
    }
    else if (string_equals(algorithm, "priority"))
    {
        schedule_process_list();
        schedule_priority();
    }
    else if (string_equals(algorithm, "mlq"))
    {
        schedule_process_list();
        schedule_mlq();
    }
    else if (string_equals(algorithm, "mlfq"))
    {
        schedule_process_list();
        schedule_mlfq();
    }
    else
    {
        print("\nUnknown scheduling algorithm.\n");
        print("Use: list, fcfs, sjf, rr, priority, mlq, mlfq\n");
    }
}


// ==================================================
// FILESYSTEM COMMANDS
// ==================================================

void command_mkdir(char *name)
{
    filesystem_mkdir(name);
}


void command_touch(char *name)
{
    filesystem_create(name);
}


void command_rm(char *name)
{
    filesystem_delete(name);
}


void command_cat(char *name)
{
    filesystem_read(name);
}


void command_open(char *name)
{
    filesystem_open(name);
}


void command_close(char *name)
{
    filesystem_close(name);
}


void command_ls(void)
{
    filesystem_list();
}


void command_fsinfo(void)
{
    filesystem_info();
}


void command_write(char *text)
{
    char filename[32];
    char *data;
    int i = 0;

    while (text[i] != ' ' &&
           text[i] != '\0' &&
           i < 31)
    {
        filename[i] = text[i];
        i++;
    }

    filename[i] = '\0';

    if (text[i] == '\0')
    {
        print("\nUsage: write filename text\n");
        return;
    }

    data = text + i + 1;

    filesystem_write(filename, data);
}


// ==================================================
// LEVEL 8: DEVICE INFORMATION
// ==================================================

void command_devices(void)
{
    print("\nMiniOS Device Status\n");

    print("VGA Display: Initialized\n");
    print("Keyboard Controller: Initialized\n");
    print("PIC: Initialized\n");

    print("IDT: ");

    if (idt_is_loaded())
        print("Loaded\n");
    else
        print("Not loaded\n");

    print("PIT Timer Frequency: ");
    print_number(timer_get_frequency());
    print(" Hz\n");

    print("Serial COM1: ");

    if (serial_is_initialized())
        print("Initialized\n");
    else
        print("Not initialized\n");

    print("IDE Disk: ");

    if (disk_is_present())
        print("Detected\n");
    else
        print("Not detected\n");
}


// ==================================================
// LEVEL 8: IDT COMMAND
// ==================================================

void command_idt(void)
{
    int i;

    print("\nInterrupt Descriptor Table\n");

    if (!idt_is_loaded())
    {
        print("IDT is not loaded.\n");
        return;
    }

    print("IDT Status: Loaded\n");
    print("IDT Entries: ");
    print_number(IDT_ENTRIES);
    print("\n");

    print("Exception Entries (0-31): ");

    for (i = 0; i < 32; i++)
    {
        if (!idt_entry_present(i))
        {
            print("\nMissing exception entry: ");
            print_number(i);
            print("\n");
            return;
        }
    }

    print("OK\n");

    print("Timer IRQ (32): ");
    print(idt_entry_present(32) ? "Present\n" : "Missing\n");

    print("Keyboard IRQ (33): ");
    print(idt_entry_present(33) ? "Present\n" : "Missing\n");

    print("Software Interrupt (48): ");
    print(idt_entry_present(48) ? "Present\n" : "Missing\n");
}


// ==================================================
// LEVEL 8: IRQ COMMAND
// ==================================================

void command_irq(void)
{
    print("\nInterrupt Information\n");

    print("PIC Master Vector: 32\n");
    print("PIC Slave Vector: 40\n");

    print("IRQ 0: Programmable Timer\n");
    print("IRQ 1: Keyboard Controller\n");

    print("Timer Interrupts: ");
    print_number(timer_get_ticks());
    print("\n");

    print("Keyboard Interrupts: ");
    print_number(keyboard_get_interrupt_count());
    print("\n");
}


// ==================================================
// LEVEL 8: TIMER COMMAND
// ==================================================

void command_timer(void)
{
    print("\nProgrammable Interval Timer\n");

    print("Frequency: ");
    print_number(timer_get_frequency());
    print(" Hz\n");

    print("Timer Ticks: ");
    print_number(timer_get_ticks());
    print("\n");
}


// ==================================================
// LEVEL 8: KEYBOARD COMMAND
// ==================================================

void command_keyboard(void)
{
    print("\nKeyboard Device\n");

    print("Data Port: 0x60\n");
    print("Interrupt: IRQ 1\n");

    print("Keyboard Interrupt Count: ");
    print_number(keyboard_get_interrupt_count());
    print("\n");
}


// ==================================================
// LEVEL 8: DISPLAY COMMAND
// ==================================================

void command_display(void)
{
    print("\nDisplay Test\n");

    display_test();
}


// ==================================================
// LEVEL 8: DISK COMMAND
// ==================================================

void command_disk(void)
{
    print("\nIDE Disk Information\n");

    if (!disk_is_present())
    {
        print("No IDE disk detected.\n");
        return;
    }

    print("IDE Disk: Detected\n");
    print("Sector Count: ");
    print_number((int)disk_get_sector_count());
    print("\n");

    print("ATA IDENTIFY: Successful\n");
}


// ==================================================
// LEVEL 8: SERIAL COMMAND
// ==================================================

void command_serial(void)
{
    print("\nSerial Port Test\n");

    if (!serial_is_initialized())
    {
        print("Serial port is not initialized.\n");
        return;
    }

    print("COM1: Initialized\n");

    if (serial_loopback_test())
    {
        print("Serial Loopback Test: PASS\n");
    }
    else
    {
        print("Serial Loopback Test: FAIL\n");
    }
}


// ==================================================
// LEVEL 8: SOFTWARE INTERRUPT TEST
// ==================================================

void command_inttest(void)
{
    unsigned int before;
    unsigned int after;

    before = software_interrupt_count;

    /*
     * FIX: the old code executed a bare "int $0x30", so EAX held whatever
     * the compiler left there.  If that value happened to be 1 or 2 the
     * dispatcher would run write()/read() with garbage arguments.
     * Use the well-defined no-operation system call instead.
     */
    syscall_nop();

    after = software_interrupt_count;

    print("\nSoftware Interrupt Test\n");

    print("Interrupt Vector: 48 (0x30)\n");

    print("Before: ");
    print_number((int)before);
    print("\n");

    print("After: ");
    print_number((int)after);
    print("\n");

    if (after == before + 1)
    {
        print("Software Interrupt Test: PASS\n");
    }
    else
    {
        print("Software Interrupt Test: FAIL\n");
    }
}

// ==================================================
// EXECUTE COMMAND
// ==================================================

void execute_command(void)
{
    if (input_length == 0)
    {
        return;
    }

    if (string_equals(input_buffer, "help"))
    {
        command_help();
    }
    else if (string_equals(input_buffer, "clear"))
    {
        clear_screen();
    }
    else if (string_equals(input_buffer, "info"))
    {
        command_info();
    }
    else if (string_equals(input_buffer, "mem"))
    {
        command_mem();
    }
    else if (string_equals(input_buffer, "ps"))
    {
        command_ps();
    }
    else if (string_starts_with(input_buffer, "create "))
    {
        command_create(input_buffer + 7);
    }
    else if (string_starts_with(input_buffer, "kill "))
    {
        command_kill(input_buffer + 5);
    }
    else if (string_starts_with(input_buffer, "wait "))
    {
        command_wait(input_buffer + 5);
    }
    else if (string_starts_with(input_buffer, "schedule "))
    {
        command_schedule(input_buffer + 9);
    }
    else if (string_equals(input_buffer, "ls"))
    {
        command_ls();
    }
    else if (string_starts_with(input_buffer, "mkdir "))
    {
        command_mkdir(input_buffer + 6);
    }
    else if (string_starts_with(input_buffer, "touch "))
    {
        command_touch(input_buffer + 6);
    }
    else if (string_starts_with(input_buffer, "write "))
    {
        command_write(input_buffer + 6);
    }
    else if (string_starts_with(input_buffer, "cat "))
    {
        command_cat(input_buffer + 4);
    }
    else if (string_starts_with(input_buffer, "rm "))
    {
        command_rm(input_buffer + 3);
    }
    else if (string_starts_with(input_buffer, "open "))
    {
        command_open(input_buffer + 5);
    }
    else if (string_starts_with(input_buffer, "close "))
    {
        command_close(input_buffer + 6);
    }
    else if (string_equals(input_buffer, "fsinfo"))
    {
        command_fsinfo();
    }

    // Level 8 commands
    else if (string_equals(input_buffer, "devices"))
    {
        command_devices();
    }
    else if (string_equals(input_buffer, "idt"))
    {
        command_idt();
    }
    else if (string_equals(input_buffer, "irq"))
    {
        command_irq();
    }
    else if (string_equals(input_buffer, "timer"))
    {
        command_timer();
    }
    else if (string_equals(input_buffer, "keyboard"))
    {
        command_keyboard();
    }
    else if (string_equals(input_buffer, "display"))
    {
        command_display();
    }
    else if (string_equals(input_buffer, "disk"))
    {
        command_disk();
    }
    else if (string_equals(input_buffer, "serial"))
    {
        command_serial();
    }
    else if (string_equals(input_buffer, "inttest"))
    {
        command_inttest();
    }

    // Level 9 commands
    else if (string_equals(input_buffer, "syscalls"))
    {
        command_syscalls();
    }
    else if (string_starts_with(input_buffer, "systrace"))
    {
        command_systrace(input_buffer + 8);
    }
    else if (string_equals(input_buffer, "syswrite"))
    {
        command_syswrite();
    }
    else if (string_equals(input_buffer, "sysread"))
    {
        command_sysread();
    }
    else if (string_equals(input_buffer, "sysfdtest"))
    {
        command_sysfdtest();
    }
    else if (string_equals(input_buffer, "sysmalloc"))
    {
        command_sysmalloc();
    }
    else if (string_equals(input_buffer, "sysfree"))
    {
        command_sysfree();
    }
    else if (string_equals(input_buffer, "sysfork"))
    {
        command_sysfork();
    }
    else if (string_equals(input_buffer, "sysexit"))
    {
        command_sysexit();
    }
    else if (string_equals(input_buffer, "sysexec"))
    {
        command_sysexec();
    }
    else if (string_equals(input_buffer, "sysdemo"))
    {
        command_sysdemo();
    }
    else if (string_equals(input_buffer, "heap"))
    {
        command_heap();
    }

    else if (string_equals(input_buffer, "reboot"))
    {
        command_reboot();
    }
    else if (string_starts_with(input_buffer, "echo "))
    {
        command_echo(input_buffer + 5);
    }
    else
    {
        print("\nUnknown command: ");
        print(input_buffer);
        print("\nType 'help' for available commands.\n");
    }

    /*
     * Safety net (like crt0 calling exit() when main() returns):
     * a forked child that runs a shell command and simply returns would
     * otherwise fall into the shell's main loop and become a SECOND
     * shell.  Only PID 1 may continue into the shell loop.
     */
    if (syscall_getpid() != SHELL_PID)
    {
        syscall_exit(0);
    }
}


// ==================================================
// RESET INPUT
// ==================================================

void reset_input(void)
{
    int i;

    input_length = 0;

    for (i = 0; i < INPUT_SIZE; i++)
    {
        input_buffer[i] = '\0';
    }
}


// ==================================================
// KEYBOARD INTERRUPT HANDLER
// Called by keyboard.asm
// ==================================================



void keyboard_handler_main(void)
{
    unsigned char scancode;
    char character;

    scancode = inb(KEYBOARD_DATA_PORT);

    keyboard_record_interrupt();

    // Detect the extended keyboard prefix.
    if (scancode == 0xE0)
    {
        keyboard_extended = 1;
        pic_send_eoi(1);
        return;
    }

    // Handle extended keys.
    if (keyboard_extended)
    {
        keyboard_extended = 0;

        // Ignore extended key releases.
        if (scancode & 0x80)
        {
            pic_send_eoi(1);
            return;
        }

        // Page Up: scroll to older output.
        if (scancode == 0x49)
        {
            scroll_screen(-1);
            pic_send_eoi(1);
            return;
        }

        // Page Down: scroll to newer output.
        if (scancode == 0x51)
        {
            scroll_screen(1);
            pic_send_eoi(1);
            return;
        }

        // Ignore other extended keys.
        pic_send_eoi(1);
        return;
    }

    // Ignore normal key-release scancodes.
    if (scancode & 0x80)
    {
        pic_send_eoi(1);
        return;
    }

    if (scancode < 128)
    {
        character = keyboard_map[scancode];

        if (character != 0)
        {
            // Give priority to an active syscall read().
            if (syscall_keyboard_input_char(character))
            {
                pic_send_eoi(1);
                return;
            }

            if (!command_pending && !command_running)
            {
                // ENTER
                if (character == '\n')
                {
                    print_char('\n');
                    command_pending = 1;
                }

                // BACKSPACE
                else if (character == '\b')
                {
                    if (input_length > 0)
                    {
                        input_length--;

                        input_buffer[input_length] = '\0';

                        print_char('\b');
                    }
                }

                // NORMAL CHARACTER
                else
                {
                    if (input_length < INPUT_SIZE - 1)
                    {
                        input_buffer[input_length] = character;
                        input_length++;

                        input_buffer[input_length] = '\0';

                        print_char(character);
                    }
                }
            }
        }
    }

    // Send exactly one EOI for keyboard IRQ1.
    pic_send_eoi(1);
}


// ==================================================
// KERNEL MAIN
// ==================================================

void kernel_main(void)
{
    // Disable CPU interrupts during initialization.
    __asm__ volatile ("cli");

    clear_screen();

    print("================================\n");
    print("       MiniOS Level 9\n");
    print("================================\n\n");

    print("Initializing system...\n");

    // ----------------------------------------------
    // LEVEL 6: MEMORY MANAGEMENT
    // ----------------------------------------------

    memory_init();
    print("Memory Manager: OK\n");

    heap_init();
    print("Kernel Heap: OK (");
    print_number((int)heap_total_bytes() / 1024);
    print(" KB)\n");

    // ----------------------------------------------
    // LEVEL 6: PROCESS MANAGEMENT
    // ----------------------------------------------

    process_init();
    print("Process Manager: OK\n");

    // ----------------------------------------------
    // LEVEL 6: CPU SCHEDULER
    // ----------------------------------------------

    scheduler_init();
    print("CPU Scheduler: OK\n");

    // ----------------------------------------------
    // LEVEL 7: FILESYSTEM
    // ----------------------------------------------

    filesystem_init();
    print("File System: OK\n");

    // ----------------------------------------------
    // SHELL
    // ----------------------------------------------

    reset_input();

    // ----------------------------------------------
    // LEVEL 8: DISPLAY
    // ----------------------------------------------

    display_init();
    print("Display: OK\n");

    // ----------------------------------------------
    // LEVEL 8: SERIAL
    // ----------------------------------------------

    serial_init();

    if (serial_is_initialized())
        print("Serial Port: OK\n");
    else
        print("Serial Port: Not detected\n");

    // ----------------------------------------------
    // LEVEL 8: DISK
    // ----------------------------------------------

    disk_init();

    if (disk_identify())
        print("IDE Disk: Detected\n");
    else
        print("IDE Disk: Not detected\n");

    // ----------------------------------------------
    // LEVEL 8: KEYBOARD
    // ----------------------------------------------

    keyboard_init();
    print("Keyboard: OK\n");

    // ----------------------------------------------
    // LEVEL 8: PIC
    // ----------------------------------------------

    pic_remap();
    print("PIC: Remapped\n");

    // ----------------------------------------------
    // LEVEL 8: IDT
    // ----------------------------------------------

    idt_init();

    if (idt_is_loaded())
        print("IDT: Loaded\n");
    else
        print("IDT: Failed\n");

    // ----------------------------------------------
    // LEVEL 8: TIMER
    // ----------------------------------------------

    timer_init(100);
    print("PIT Timer: Initialized\n");

    // ----------------------------------------------
    // LEVEL 9: SYSTEM CALLS (IDT vector 0x30 is set in idt_init)
    // ----------------------------------------------

    print("System Calls: OK (int 0x30)\n");

    // ----------------------------------------------
    // ENABLE INTERRUPTS
    // ----------------------------------------------

    print("\nSystem initialization complete.\n");

    // Enable hardware interrupts only after the IDT
    // and interrupt handlers have been initialized.
    __asm__ volatile ("sti");

    print("\nType 'help' for commands.\n");
    print("\n> ");

    // ----------------------------------------------
    // MAIN KERNEL LOOP
    // ----------------------------------------------

    while (1)
{
    if (command_pending)
    {
        /*
         * Protect the command flags and input buffer
         * while transferring control to the main loop.
         */
        __asm__ volatile ("cli");

        if (command_pending)
        {
            command_pending = 0;
            command_running = 1;

            // Re-enable interrupts before executing commands.
            __asm__ volatile ("sti");

            // Execute the command outside the keyboard IRQ.
            execute_command();

            /*
             * Protect the shell state while resetting
             * the input buffer.
             */
            __asm__ volatile ("cli");

            reset_input();
            command_running = 0;

            __asm__ volatile ("sti");

            // Display the next shell prompt.
            print("\n> ");
        }
        else
        {
            __asm__ volatile ("sti");
        }
    }
    else
    {
        // Wait for the next hardware interrupt.
        __asm__ volatile ("hlt");
    }
}
}
