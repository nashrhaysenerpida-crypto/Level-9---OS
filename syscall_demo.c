#include "syscall_demo.h"
#include "syscall.h"
#include "process.h"
#include "memory.h"
#include "filesystem.h"
#include "programs.h"
#include "timer.h"

extern void print(char *text);
extern void print_char(char character);
extern void print_number(int number);
extern void set_text_color(unsigned char color);
extern void clear_screen(void);
extern int cursor_column;

/* ==================================================
 * COLOURS
 * ================================================== */

#define COL_NORMAL 0x07
#define COL_WHITE  0x0F
#define COL_PASS   0x0A     /* light green   */
#define COL_FAIL   0x0C     /* light red     */
#define COL_PARENT 0x09     /* light blue    */
#define COL_CHILD  0x0D     /* light magenta */
#define COL_KERNEL 0x0E     /* yellow        */
#define COL_FLOW   0x0B     /* cyan          */
#define COL_TITLE  0x1F     /* white on blue */

static int checks_passed = 0;
static int checks_failed = 0;
static int in_full_demo = 0;


/* ==================================================
 * PRINTING HELPERS
 * ================================================== */

static int text_length(char *text)
{
    int length = 0;

    while (text[length] != '\0')
        length++;

    return length;
}

static void say(unsigned char color, char *text)
{
    set_text_color(color);
    print(text);
    set_text_color(COL_NORMAL);
}

static void say_value(unsigned char color, char *before, int value, char *after)
{
    set_text_color(color);
    print(before);
    print_number(value);
    print(after);
    set_text_color(COL_NORMAL);
}

static void print_hex(unsigned int value)
{
    char digits[] = "0123456789ABCDEF";
    int shift;

    print("0x");

    for (shift = 28; shift >= 0; shift -= 4)
        print_char(digits[(value >> shift) & 0xF]);
}

static void print_padded(int value, int width)
{
    int digits = 1;
    int copy = value;

    if (copy < 0)
    {
        digits++;
        copy = -copy;
    }

    while (copy >= 10)
    {
        copy /= 10;
        digits++;
    }

    while (digits < width)
    {
        print(" ");
        digits++;
    }

    print_number(value);
}

static void say_hex(unsigned char color, char *before, unsigned int value, char *after)
{
    set_text_color(color);
    print(before);
    print_hex(value);
    print(after);
    set_text_color(COL_NORMAL);
}

/* title bar: white on blue, padded across the screen */
static void banner(char *title)
{
    int length = text_length(title);
    int i;

    print("\n");
    set_text_color(COL_TITLE);
    print(" ");
    print(title);

    for (i = length + 1; i < 79; i++)
        print(" ");

    set_text_color(COL_NORMAL);
    print("\n");
}

static void flow(char *text)
{
    say(COL_FLOW, text);
    print("\n");
}

static void step(char *text)
{
    print("\n");
    say(COL_WHITE, text);
    print("\n");
}

static void check(int ok, char *text)
{
    if (ok)
    {
        checks_passed++;
        say(COL_PASS, "  [ PASS ] ");
    }
    else
    {
        checks_failed++;
        say(COL_FAIL, "  [ FAIL ] ");
    }

    print(text);
    print("\n");
}

static void check_value(int ok, char *before, int value, char *after)
{
    if (ok)
    {
        checks_passed++;
        say(COL_PASS, "  [ PASS ] ");
    }
    else
    {
        checks_failed++;
        say(COL_FAIL, "  [ FAIL ] ");
    }

    print(before);
    print_number(value);
    print(after);
    print("\n");
}

static void check_hex(int ok, char *before, unsigned int value, char *after)
{
    if (ok)
    {
        checks_passed++;
        say(COL_PASS, "  [ PASS ] ");
    }
    else
    {
        checks_failed++;
        say(COL_FAIL, "  [ FAIL ] ");
    }

    print(before);
    print_hex(value);
    print(after);
    print("\n");
}

static void demo_start(char *title, char *flow_text)
{
    if (in_full_demo)
        clear_screen();

    banner(title);
    flow(flow_text);
}

/* "Press ENTER" pause.  It uses the read() system call itself. */
static void page_break(char *message)
{
    char buffer[8];
    int was_tracing = syscall_get_trace();

    syscall_set_trace(0);

    print("\n");
    say(COL_KERNEL, message);
    print("\n");

    syscall_read(buffer, sizeof(buffer));

    syscall_set_trace(was_tracing);

    clear_screen();
}

static void demo_summary(void)
{
    print("\n");

    if (checks_failed == 0)
    {
        say_value(COL_PASS, "  RESULT: ", checks_passed, " checks passed, 0 failed - SUCCESS\n");
    }
    else
    {
        set_text_color(COL_FAIL);
        print("  RESULT: ");
        print_number(checks_passed);
        print(" passed, ");
        print_number(checks_failed);
        print(" FAILED\n");
        set_text_color(COL_NORMAL);
    }
}

static void demo_reset_counts(void)
{
    checks_passed = 0;
    checks_failed = 0;
}

static void pause_ms(unsigned int milliseconds)
{
    timer_sleep_ms(milliseconds);
}

/* Reap leftover zombie children of the shell from an aborted demo. */
static void reap_leftovers(void)
{
    int guard = 0;

    while (guard < MAX_PROCESSES && syscall_wait(-1, 0) > 0)
        guard++;
}


/* ==================================================
 * HEAP MAP
 * ================================================== */

static void show_heap_map(void)
{
    int index = 0;
    unsigned int address;
    unsigned int size;
    int is_free;
    int owner;

    say(COL_WHITE, "  HEAP MAP    address        size  state  owner\n");

    while (heap_get_block(index, &address, &size, &is_free, &owner))
    {
        if (index < 7)
        {
            print("    #");
            print_number(index);
            print("   ");
            print_hex(address);
            print("  ");
            print_padded((int)size, 6);
            print("  ");

            if (is_free)
            {
                say(COL_NORMAL, "FREE   ");
                print("-\n");
            }
            else
            {
                say(COL_PASS, "USED   ");
                print("PID ");
                print_number(owner);
                print("\n");
            }
        }
        else if (index == 7)
        {
            print("    ... more blocks ...\n");
        }

        index++;
    }

    say_value(COL_NORMAL, "  total: ", heap_block_count(), " block(s), ");
    say_value(COL_NORMAL, "", (int)heap_used_bytes(), " bytes used, ");
    say_value(COL_NORMAL, "", (int)heap_free_bytes(), " bytes free\n");
}

void command_heap(void)
{
    banner("KERNEL HEAP");
    say_hex(COL_NORMAL, "  64 KB heap taken from the frame allocator, first block at ",
            heap_total_bytes() ? 0x100000 : 0, "\n");
    show_heap_map();
}


/* ==================================================
 * syscalls  -  the table
 * ================================================== */

static char *syscall_args[SYSCALL_COUNT] =
{
    "-", "fd, buf, len", "fd, buf, size", "name, flags", "fd", "code",
    "-", "name", "size", "pointer", "pid, &status", "-", "-"
};

static char *syscall_text[SYSCALL_COUNT] =
{
    "no operation (used by inttest)",
    "bytes -> screen (fd 1) or file",
    "keyboard line (fd 0) or file",
    "open / create a file -> fd",
    "release a file descriptor",
    "terminate -> ZOMBIE, never returns",
    "clone process: 0 in child, PID in parent",
    "replace process image with a program",
    "allocate heap memory",
    "release heap memory",
    "block until a child exits, reap zombie",
    "current process id",
    "give the CPU to another READY process"
};

void command_syscalls(void)
{
    int i;

    banner("MiniOS SYSTEM CALL TABLE");
    say(COL_FLOW, "  int 0x30:  EAX = number   EBX, ECX, EDX = arguments   EAX = result\n\n");

    say(COL_WHITE, "  NO  NAME    ARGUMENTS      CALLS  WHAT IT DOES\n");

    for (i = 0; i < SYSCALL_COUNT; i++)
    {
        print("  ");
        print_padded(i, 2);
        print("  ");

        say(COL_KERNEL, syscall_name(i));

        {
            int pad = 8 - text_length(syscall_name(i));

            while (pad-- > 0)
                print(" ");
        }

        print(syscall_args[i]);

        {
            int pad = 15 - text_length(syscall_args[i]);

            while (pad-- > 0)
                print(" ");
        }

        print_padded((int)syscall_get_count(i), 4);
        print("  ");
        print(syscall_text[i]);
        print("\n");
    }

    say_value(COL_NORMAL, "\n  total software interrupts handled: ",
              (int)software_interrupt_count, "\n");

    say(COL_NORMAL, "  trace mode: ");
    say(syscall_get_trace() ? COL_PASS : COL_NORMAL,
        syscall_get_trace() ? "ON" : "off");
    print("   (systrace on / systrace off)\n");
}

void command_systrace(char *argument)
{
    while (*argument == ' ')
        argument++;

    if (argument[0] == 'o' && argument[1] == 'n' && argument[2] == '\0')
    {
        syscall_set_trace(1);
        say(COL_PASS, "\nSystem call tracing: ON\n");
        print("Every int 0x30 now prints the registers and what the kernel did.\n");
    }
    else if (argument[0] == 'o' && argument[1] == 'f' &&
             argument[2] == 'f' && argument[3] == '\0')
    {
        syscall_set_trace(0);
        print("\nSystem call tracing: off\n");
    }
    else
    {
        print("\nUsage: systrace on | systrace off\n");
        print("Currently: ");
        print(syscall_get_trace() ? "ON\n" : "off\n");
    }
}


/* ==================================================
 * DEMO: write()
 * ================================================== */

void command_syswrite(void)
{
    char message[] = "Hello MiniOS from write()!\n";
    int length = text_length(message);
    int result;

    if (!in_full_demo)
        demo_reset_counts();

    demo_start("write()  -  send bytes to the screen",
               "Application -> write() -> System Call Handler -> Display Driver -> Screen");

    step("Step 1:  write(1, \"Hello MiniOS from write()!\", 27)");

    syscall_set_trace(1);
    result = syscall_write_fd(STDOUT_FD, message, (unsigned int)length);
    syscall_set_trace(0);

    check_value(result == length, "write() returned ", result,
                " = number of bytes sent to the screen");

    pause_ms(500);

    step("Step 2:  write(1, NULL, 5)   - the kernel must refuse a bad pointer");

    syscall_set_trace(1);
    result = syscall_write_fd(STDOUT_FD, 0, 5);
    syscall_set_trace(0);

    check(result == -1, "NULL buffer rejected (returned -1), no crash");

    step("Step 3:  write(99, \"x\", 1) - fd 99 is not open");

    syscall_set_trace(1);
    result = syscall_write_fd(99, "x", 1);
    syscall_set_trace(0);

    check(result == -1, "invalid file descriptor rejected (returned -1)");

    if (!in_full_demo)
        demo_summary();
}


/* ==================================================
 * DEMO: read()
 * ================================================== */

void command_sysread(void)
{
    char buffer[64];
    int count;
    int actual;

    if (!in_full_demo)
        demo_reset_counts();

    demo_start("read()  -  get a line from the keyboard",
               "Keyboard -> IRQ1 -> Keyboard Handler -> read buffer -> read() returns");

    step("Step 1:  read(0, buffer, 64)   - the process now BLOCKS");
    say(COL_KERNEL, "  The CPU sleeps (hlt) until you type.  Type something + ENTER.\n");

    syscall_set_trace(1);
    count = syscall_read(buffer, sizeof(buffer));
    syscall_set_trace(0);

    actual = (count >= 0) ? text_length(buffer) : -1;

    print("\n");
    say_value(COL_WHITE, "  read() returned ", count, " byte(s)\n");
    say(COL_WHITE, "  text received : ");
    print(buffer);
    print("\n");

    check(count >= 0, "read() succeeded");
    check(count == actual, "byte count equals the length of the text received");

    if (!in_full_demo)
        demo_summary();
}


/* ==================================================
 * DEMO: open() / close() + file I/O
 * ================================================== */

void command_sysfdtest(void)
{
    char buffer[64];
    char text[] = "Hello from a file descriptor!";
    int fd;
    int fd2;
    int result;
    int ok;
    int i;

    if (!in_full_demo)
        demo_reset_counts();

    demo_start("open() / close()  -  file descriptors",
               "Application -> open() -> System Call Handler -> File System -> fd");

    /* leftovers from an earlier run would hide the O_CREATE step */
    if (filesystem_find_file("fdtest.txt") != -1)
    {
        say(COL_NORMAL, "  (removing fdtest.txt left over from a previous run)\n");
        filesystem_delete("fdtest.txt");
    }

    step("Step 1:  fd = open(\"fdtest.txt\", O_CREATE)   - file does not exist yet");

    syscall_set_trace(1);
    fd = syscall_open_flags("fdtest.txt", O_CREATE);
    syscall_set_trace(0);

    check_value(fd >= FIRST_FILE_DESCRIPTOR, "open() returned file descriptor ", fd,
                " (0,1,2 are reserved)");

    step("Step 2:  write(fd, \"Hello from a file descriptor!\", 29)");

    syscall_set_trace(1);
    result = syscall_write_fd(fd, text, (unsigned int)text_length(text));
    syscall_set_trace(0);

    check_value(result == text_length(text), "wrote ", result, " bytes INTO THE FILE (not the screen)");

    step("Step 3:  close(fd)");

    syscall_set_trace(1);
    result = syscall_close(fd);
    syscall_set_trace(0);

    check(result == 0, "close() returned 0, descriptor released");

    step("Step 4:  close(fd) AGAIN - must be rejected");

    syscall_set_trace(1);
    result = syscall_close(fd);
    syscall_set_trace(0);

    check(result == -1, "second close() rejected (returned -1)");

    page_break("-- ENTER: re-open the file and read the data back --");

    banner("open() / close()  -  part 2: is the data really in the file?");

    step("Step 5:  fd = open(\"fdtest.txt\")  then  read(fd, buffer, 64)");

    fd2 = syscall_open("fdtest.txt");

    syscall_set_trace(1);
    result = syscall_read_fd(fd2, buffer, sizeof(buffer));
    syscall_set_trace(0);

    say(COL_WHITE, "  read back: \"");
    print(buffer);
    print("\"\n");

    ok = (result == text_length(text));

    for (i = 0; ok && i < result; i++)
    {
        if (buffer[i] != text[i])
            ok = 0;
    }

    check(ok, "data read back is identical to what was written");

    syscall_close(fd2);

    step("Step 6:  open(\"missing.txt\") without O_CREATE");

    syscall_set_trace(1);
    result = syscall_open("missing.txt");
    syscall_set_trace(0);

    check(result == -1, "opening a file that does not exist fails (-1)");

    step("Step 7:  write() to the closed descriptor");

    result = syscall_write_fd(fd, "late", 4);

    check(result == -1, "write to a closed fd is rejected (-1)");

    say(COL_NORMAL, "\n  Tip: type  cat fdtest.txt  - the file is really there.\n");

    if (!in_full_demo)
        demo_summary();
}


/* ==================================================
 * DEMO: malloc()
 * ================================================== */

void command_sysmalloc(void)
{
    char *a;
    char *b;
    char *c;
    char *p;
    char message[] = "MiniOS";
    int baseline;
    int ok;
    int i;

    if (!in_full_demo)
        demo_reset_counts();

    demo_start("malloc()  -  allocate memory from the kernel heap",
               "Application -> malloc() -> System Call Handler -> Heap Allocator -> RAM");

    baseline = (int)heap_used_bytes();

    say_value(COL_NORMAL, "  heap before: ", baseline, " bytes in use\n");

    step("Step 1:  a = malloc(32)");

    syscall_set_trace(1);
    a = (char *)syscall_malloc(32);
    syscall_set_trace(0);

    check_hex(a != 0, "a = ", (unsigned int)a, " (non-NULL pointer into the heap)");

    step("Step 2:  b = malloc(100)   c = malloc(64)");

    b = (char *)syscall_malloc(100);
    c = (char *)syscall_malloc(64);

    check_hex(b != 0 && b != a, "b = ", (unsigned int)b, " (different block)");
    check_hex(c != 0 && c != a && c != b, "c = ", (unsigned int)c, " (different block)");

    step("Step 3:  use the memory - copy \"MiniOS\" into a[] and read it back");

    for (i = 0; i < 7; i++)
        a[i] = message[i];

    ok = 1;

    for (i = 0; i < 7; i++)
    {
        if (a[i] != message[i])
            ok = 0;
    }

    say(COL_WHITE, "  a[] now contains: \"");
    print(a);
    print("\"\n");

    check(ok, "memory is writable and keeps its contents");

    print("\n");
    show_heap_map();

    page_break("-- ENTER: bad requests, then clean up --");

    banner("malloc()  -  part 2");

    step("Step 4:  malloc(0)  and  malloc(1000000)  must fail safely");

    syscall_set_trace(1);
    p = (char *)syscall_malloc(0);
    syscall_set_trace(0);
    check(p == 0, "malloc(0) returned NULL");

    syscall_set_trace(1);
    p = (char *)syscall_malloc(1000000);
    syscall_set_trace(0);
    check(p == 0, "malloc(1,000,000) returned NULL (heap is only 64 KB)");

    step("Step 5:  clean up with free(a), free(b), free(c)");

    syscall_free(a);
    syscall_free(b);
    syscall_free(c);

    check_value((int)heap_used_bytes() == baseline, "heap back to ", (int)heap_used_bytes(),
                " bytes in use - no leak");

    if (!in_full_demo)
        demo_summary();
}


/* ==================================================
 * DEMO: free()
 * ================================================== */

void command_sysfree(void)
{
    char *a;
    char *b;
    char *c;
    char *d;
    int blocks_before;
    int result;
    int baseline;

    if (!in_full_demo)
        demo_reset_counts();

    demo_start("free()  -  give memory back to the heap",
               "Application -> free() -> System Call Handler -> Heap Allocator (merge)");

    baseline = (int)heap_used_bytes();

    say(COL_NORMAL, "  setup: a = malloc(64)   b = malloc(128)   c = malloc(64)\n");

    a = (char *)syscall_malloc(64);
    b = (char *)syscall_malloc(128);
    c = (char *)syscall_malloc(64);

    check(a != 0 && b != 0 && c != 0, "three blocks allocated side by side");

    show_heap_map();

    step("Step 1:  free(b)   - the middle block");

    syscall_set_trace(1);
    result = syscall_free(b);
    syscall_set_trace(0);

    check(result == 0, "free(b) returned 0");

    show_heap_map();

    page_break("-- ENTER: reuse, merging and error handling --");

    banner("free()  -  part 2");

    step("Step 2:  d = malloc(100)   - first-fit should REUSE the freed hole");

    d = (char *)syscall_malloc(100);

    check_hex(d == b, "d = ", (unsigned int)d, d == b ? " = the address b had (memory reused)"
                                                      : " (different address)");

    step("Step 3:  free(d), free(a)   - neighbouring free blocks MERGE");

    blocks_before = heap_block_count();

    syscall_free(d);
    syscall_free(a);

    check_value(heap_block_count() < blocks_before, "block count dropped from ", blocks_before,
                " (free neighbours were coalesced)");

    step("Step 4:  free(a) AGAIN   - double free");

    syscall_set_trace(1);
    result = syscall_free(a);
    syscall_set_trace(0);

    check_value(result == HEAP_ERR_DOUBLE, "double free detected and rejected (returned ", result, ")");

    step("Step 5:  free(a+4)  and  free(NULL)   - pointers that are not blocks");

    result = syscall_free(a + 4);
    check(result == HEAP_ERR_INVALID, "free(pointer into the middle of a block) rejected");

    result = syscall_free(0);
    check(result == HEAP_ERR_INVALID, "free(NULL) rejected");

    step("Step 6:  free(c)   - last block");

    syscall_free(c);

    check_value((int)heap_used_bytes() == baseline && heap_block_count() == 1,
                "heap is one single free block again, used = ", (int)heap_used_bytes(), "");

    if (!in_full_demo)
        demo_summary();
}


/* ==================================================
 * DEMO: fork()
 * ================================================== */

void command_sysfork(void)
{
    int shared = 100;              /* lives on the stack -> gets COPIED  */
    int status = -1;
    int pid;
    int frames_before;
    int my_pid;

    if (!in_full_demo)
        demo_reset_counts();

    reap_leftovers();

    demo_start("fork()  -  create a child process",
               "Parent -> fork() -> System Call Handler -> new PCB + copy of the stack");

    frames_before = (int)get_free_frames();
    my_pid = syscall_getpid();

    say_value(COL_PARENT, "[PARENT] I am PID ", my_pid, "");
    say_value(COL_PARENT, ", my variable  shared = ", shared, "\n");
    say(COL_PARENT, "[PARENT] calling fork() ...\n");

    syscall_set_trace(1);
    pid = syscall_fork();

    /* ---- from here on TWO processes run this code ---- */

    if (pid == 0)
    {
        /* ===================== CHILD ===================== */
        say_value(COL_CHILD, "[CHILD ] fork() returned 0  ->  I am the CHILD, PID ",
                  syscall_getpid(), "\n");
        say_value(COL_CHILD, "[CHILD ] my copy of  shared = ", shared, "  (copied from parent)\n");

        shared = 999;

        say_value(COL_CHILD, "[CHILD ] I change MY copy:  shared = ", shared, "\n");
        say(COL_CHILD, "[CHILD ] calling exit(7)\n");

        syscall_exit(7);

        return;                    /* not reached */
    }

    /* ===================== PARENT ===================== */
    syscall_set_trace(0);

    if (pid < 0)
    {
        check(0, "fork() failed");
        return;
    }

    say_value(COL_PARENT, "[PARENT] fork() returned ", pid, "  ->  I am the PARENT; that is my child's PID\n");

    say(COL_PARENT, "[PARENT] process table right after fork():\n");
    process_list();

    check(pid > 0, "parent received the child's PID (> 0)");

    page_break("-- ENTER: parent calls wait(child) and the child runs --");

    banner("fork()  -  part 2: the child runs");

    say_value(COL_PARENT, "[PARENT] wait(", pid, ")  ->  I block until the child exits\n");

    syscall_set_trace(1);
    {
        int reaped = syscall_wait(pid, &status);

        syscall_set_trace(0);

        say_value(COL_PARENT, "[PARENT] wait() returned PID ", reaped, "");
        say_value(COL_PARENT, ", child exit status = ", status, "\n");
        say_value(COL_PARENT, "[PARENT] my  shared  is still ", shared,
                  "  (the child only changed its own copy)\n\n");

        check(reaped == pid, "wait() returned the child's PID");
        check_value(status == 7, "child ran its own branch (fork()==0) and exited with ", status, "");
        check_value(shared == 100, "parent's variable unchanged: shared = ", shared,
                    " (separate copies)");
        check((int)get_free_frames() == frames_before,
              "child stack freed after exit - no memory leak");
    }

    if (!in_full_demo)
        demo_summary();
}


/* ==================================================
 * DEMO: exit()
 * ================================================== */

void command_sysexit(void)
{
    int status = -1;
    int pid;
    int result;
    int frames_before;
    int heap_before;

    if (!in_full_demo)
        demo_reset_counts();

    reap_leftovers();

    demo_start("exit()  -  terminate a process",
               "Process -> exit() -> System Call Handler -> ZOMBIE -> parent wait() reaps");

    step("Step 1:  the shell (init, PID 1) calls exit(0)");

    syscall_set_trace(1);
    result = syscall_exit_checked();
    syscall_set_trace(0);

    check(result == -1, "init refused to exit (-1) - the system would have no shell");

    step("Step 2:  fork a child that mallocs memory and exits WITHOUT free()");

    frames_before = (int)get_free_frames();
    heap_before = (int)heap_used_bytes();

    pid = syscall_fork();

    if (pid == 0)
    {
        void *one = syscall_malloc(48);
        void *two = syscall_malloc(80);

        (void)one;
        (void)two;

        say_value(COL_CHILD, "[CHILD ] PID ", syscall_getpid(), " malloc'd 2 blocks and never frees them\n");
        say(COL_CHILD, "[CHILD ] calling exit(42) ...\n");

        syscall_set_trace(1);
        syscall_exit(42);

        return;
    }

    if (pid < 0)
    {
        check(0, "fork() failed");
        return;
    }

    /* child is READY but has not run: let it run now */
    syscall_yield();
    syscall_set_trace(0);

    page_break("-- ENTER: look at the process table --");

    banner("exit()  -  part 2: the zombie");

    say(COL_PARENT, "[PARENT] the child has exited, but I have not wait()ed yet:\n");
    process_list();

    check(process_get(pid) != 0 && process_get(pid)->state == PROCESS_ZOMBIE,
          "child is a ZOMBIE: gone, but its exit status is kept for the parent");
    check_value((int)heap_used_bytes() == heap_before,
                "heap blocks it forgot to free were reclaimed by exit(): used = ",
                (int)heap_used_bytes(), "");

    step("Step 3:  wait(child, &status)");

    syscall_set_trace(1);
    result = syscall_wait(pid, &status);
    syscall_set_trace(0);

    check_value(result == pid && status == 42, "wait() returned the child's exit status ", status, "");

    say(COL_PARENT, "\n[PARENT] process table after wait():\n");
    process_list();

    check(process_get(pid) == 0, "zombie reaped: the PID has disappeared");
    check((int)get_free_frames() == frames_before, "all of the child's memory is back - no leak");

    if (!in_full_demo)
        demo_summary();
}

/* exit() called from the shell itself: the kernel must refuse. */
int syscall_exit_checked(void)
{
    int result;

    __asm__ volatile (
        "int $0x30"
        : "=a"(result)
        : "0"(SYS_EXIT), "b"(0), "c"(0), "d"(0)
        : "memory", "cc"
    );

    return result;
}


/* ==================================================
 * DEMO: exec()
 * ================================================== */

static int run_in_child(char *program_name, int trace_exec)
{
    int status = -1;
    int pid;

    pid = syscall_fork();

    if (pid == 0)
    {
        int result;

        say(COL_CHILD, "[CHILD ] before exec:  I am \"fork-child\"\n");
        say(COL_CHILD, "[CHILD ] calling exec(\"");
        say(COL_CHILD, program_name);
        say(COL_CHILD, "\")\n");

        if (trace_exec)
            syscall_set_trace(1);

        result = syscall_exec(program_name);

        /* exec only returns when it FAILED */
        syscall_set_trace(0);

        say_value(COL_CHILD, "[CHILD ] exec() returned ", result,
                  "  ->  it failed, so I am still the old program\n");

        syscall_exit(3);

        return -1;
    }

    if (pid < 0)
        return -1000;

    syscall_wait(pid, &status);

    syscall_set_trace(0);

    return status;
}

void command_sysexec(void)
{
    int status;
    int result;

    if (!in_full_demo)
        demo_reset_counts();

    reap_leftovers();

    demo_start("exec()  -  replace the running program",
               "Process -> exec() -> System Call Handler -> load new image -> run it");

    step("Test 1:  fork a child, then the child does  exec(\"hello\")");

    status = run_in_child("hello", 1);

    check_value(status == 0, "new program \"hello\" ran and exited with status ", status, "");

    page_break("-- ENTER: more exec() tests --");

    banner("exec()  -  part 2");

    step("Test 2:  exec(\"nosuchprog\")   - unknown program");

    status = run_in_child("nosuchprog", 1);

    check_value(status == 3, "exec() failed and RETURNED to the caller (child exited with ", status,
                " as coded)");

    step("Test 3:  the shell (init) calls exec(\"hello\")");

    syscall_set_trace(1);
    result = syscall_exec("hello");
    syscall_set_trace(0);

    check(result == -1, "exec() on init refused - the shell is not replaced");

    step("Test 4:  fork + exec(\"counter\")   - watch it run");

    status = run_in_child("counter", 0);

    check_value(status == 0, "\"counter\" finished with status ", status, "");

    step("Test 5:  fork + exec(\"memtest\")   - malloc/free inside the new image");

    status = run_in_child("memtest", 0);

    check_value(status == 0, "\"memtest\" finished with status ", status, "");

    if (!in_full_demo)
        demo_summary();
}


/* ==================================================
 * sysdemo  -  everything, in order, with a report
 * ================================================== */

void command_sysdemo(void)
{
    char buffer[8];
    int i;

    demo_reset_counts();
    in_full_demo = 1;

    clear_screen();
    banner("MiniOS LEVEL 9  -  SYSTEM CALL DEMONSTRATION");
    print("\n");
    flow("  Application -> int 0x30 -> System Call Handler -> Kernel Service -> Hardware");
    print("\n");
    print("  Tests, in order:\n");
    print("    1. write()   2. open()/close()   3. malloc()   4. free()\n");
    print("    5. fork()    6. exit()           7. exec()      8. read()\n\n");
    print("  Every test prints what the application asks for, what the kernel\n");
    print("  does about it, and PASS / FAIL for each check.\n");

    say(COL_KERNEL, "\n  Press ENTER to start.\n");
    syscall_read(buffer, sizeof(buffer));

    command_syswrite();
    page_break("-- ENTER: next test (open/close) --");

    command_sysfdtest();
    page_break("-- ENTER: next test (malloc) --");

    command_sysmalloc();
    page_break("-- ENTER: next test (free) --");

    command_sysfree();
    page_break("-- ENTER: next test (fork) --");

    command_sysfork();
    page_break("-- ENTER: next test (exit) --");

    command_sysexit();
    page_break("-- ENTER: next test (exec) --");

    command_sysexec();
    page_break("-- ENTER: last test (read) --");

    command_sysread();
    page_break("-- ENTER: final report --");

    in_full_demo = 0;

    banner("LEVEL 9 REPORT");
    print("\n");
    say(COL_WHITE, "  NO  NAME     TIMES CALLED\n");

    for (i = 1; i < SYSCALL_COUNT; i++)
    {
        print("  ");
        print_padded(i, 2);
        print("  ");
        say(COL_KERNEL, syscall_name(i));

        {
            int pad = 9 - text_length(syscall_name(i));

            while (pad-- > 0)
                print(" ");
        }

        print_padded((int)syscall_get_count(i), 4);
        print("\n");
    }

    demo_summary();
}
