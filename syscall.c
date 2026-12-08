#include "syscall.h"
#include "filesystem.h"
#include "memory.h"
#include "process.h"
#include "programs.h"

extern struct PCB process_table[MAX_PROCESSES];

extern void print(char *text);
extern void print_char(char character);
extern void print_number(int number);
extern void set_text_color(unsigned char color);
extern int cursor_column;

/* assembly helpers (isr.asm) */
extern void fork_child_return(void);
extern void exec_jump(void (*entry)(void), unsigned int stack_top);

#define COLOR_NORMAL 0x07
#define COLOR_TRACE  0x0B      /* cyan   : system-call layer   */
#define COLOR_KERNEL 0x0E      /* yellow : kernel service      */

/* ==================================================
 * STATE
 * ================================================== */

/* blocking keyboard read() */
static volatile int read_active = 0;
static volatile int read_complete = 0;

static char *read_buffer = 0;
static unsigned int read_capacity = 0;
static volatile unsigned int read_length = 0;

/* tracing and statistics */
static volatile int trace_enabled = 0;
static unsigned int call_counts[SYSCALL_COUNT];

static char *call_names[SYSCALL_COUNT] =
{
    "nop", "write", "read", "open", "close", "exit", "fork",
    "exec", "malloc", "free", "wait", "getpid", "yield"
};

void syscall_set_trace(int enabled) { trace_enabled = enabled; }
int  syscall_get_trace(void)        { return trace_enabled; }

unsigned int syscall_get_count(int number)
{
    if (number < 0 || number >= SYSCALL_COUNT)
        return 0;

    return call_counts[number];
}

char *syscall_name(int number)
{
    if (number < 0 || number >= SYSCALL_COUNT)
        return "?";

    return call_names[number];
}


/* ==================================================
 * SMALL HELPERS
 * ================================================== */

static void print_hex(unsigned int value)
{
    char digits[] = "0123456789ABCDEF";
    int shift;

    print("0x");

    for (shift = 28; shift >= 0; shift -= 4)
        print_char(digits[(value >> shift) & 0xF]);
}

/* compact hex (no leading zeros) so trace lines fit in 80 columns */
static void print_hex_short(unsigned int value)
{
    char digits[] = "0123456789ABCDEF";
    int shift;
    int started = 0;

    print("0x");

    for (shift = 28; shift >= 0; shift -= 4)
    {
        int d = (value >> shift) & 0xF;

        if (d != 0 || started || shift == 0)
        {
            print_char(digits[d]);
            started = 1;
        }
    }
}

static void start_new_line(void)
{
    if (cursor_column != 0)
        print("\n");
}

/* A kernel-side narration line, only shown while tracing. */
static void ktrace(char *text)
{
    if (!trace_enabled)
        return;

    start_new_line();
    set_text_color(COLOR_KERNEL);
    print("  [KERNEL] ");
    print(text);
    print("\n");
    set_text_color(COLOR_NORMAL);
}

static void ktrace_number(char *before, int number, char *after)
{
    if (!trace_enabled)
        return;

    start_new_line();
    set_text_color(COLOR_KERNEL);
    print("  [KERNEL] ");
    print(before);
    print_number(number);
    print(after);
    print("\n");
    set_text_color(COLOR_NORMAL);
}

static void ktrace_hex(char *before, unsigned int value, char *after)
{
    if (!trace_enabled)
        return;

    start_new_line();
    set_text_color(COLOR_KERNEL);
    print("  [KERNEL] ");
    print(before);
    print_hex(value);
    print(after);
    print("\n");
    set_text_color(COLOR_NORMAL);
}

static void trace_enter(struct SyscallRegisters *registers)
{
    if (!trace_enabled)
        return;

    start_new_line();
    set_text_color(COLOR_TRACE);

    print("  [SYSCALL] int 0x30 EAX=");
    print_number((int)registers->eax);
    print("(");
    print(syscall_name((int)registers->eax));
    print(") EBX=");
    print_hex_short(registers->ebx);
    print(" ECX=");
    print_hex_short(registers->ecx);
    print(" EDX=");
    print_hex_short(registers->edx);
    print("\n");

    set_text_color(COLOR_NORMAL);
}

static void trace_return(int result)
{
    if (!trace_enabled)
        return;

    start_new_line();
    set_text_color(COLOR_TRACE);

    print("  [SYSCALL] iret -> EAX=");
    print_number(result);
    print("\n");

    set_text_color(COLOR_NORMAL);
}


/*
 * Pointer checks.  MiniOS has one flat address space (everything runs in
 * ring 0), so the kernel cannot tell "user" from "kernel" memory.  What
 * it CAN do is reject obviously bogus pointers instead of crashing:
 * NULL, the low 4 KB, wrap-around and anything beyond the 128 MB of RAM.
 */
#define RAM_LIMIT 0x08000000u

static int pointer_ok(unsigned int pointer, unsigned int length)
{
    if (pointer < 0x1000)
        return 0;

    if (pointer + length < pointer)
        return 0;

    if (pointer + length > RAM_LIMIT)
        return 0;

    return 1;
}

/* Length of a string, or -1 if it is not valid / too long. */
static int safe_string_length(char *text, unsigned int maximum)
{
    unsigned int i;

    if (!pointer_ok((unsigned int)text, 1))
        return -1;

    for (i = 0; i < maximum; i++)
    {
        if (!pointer_ok((unsigned int)text + i, 1))
            return -1;

        if (text[i] == '\0')
            return (int)i;
    }

    return -1;
}


/* ==================================================
 * KEYBOARD INPUT FOR A BLOCKING read()
 *
 * Returns:
 * 1 = character handled by syscall read
 * 0 = normal shell input should handle it
 * ================================================== */

int syscall_keyboard_input_char(char character)
{
    if (!read_active)
        return 0;

    if (character == '\n')
    {
        print("\n");
        read_complete = 1;
        return 1;
    }

    if (character == '\b')
    {
        if (read_length > 0)
        {
            read_length--;
            read_buffer[read_length] = '\0';
            print("\b");
        }

        return 1;
    }

    if (read_length + 1 < read_capacity)
    {
        char output[2];

        read_buffer[read_length] = character;
        read_length++;

        read_buffer[read_length] = '\0';

        output[0] = character;
        output[1] = '\0';

        print(output);
    }

    return 1;
}


/* ==================================================
 * SERVICE: write(fd, buffer, length)
 * ================================================== */

static int service_write(int fd, char *buffer, unsigned int length)
{
    unsigned int i;

    if (length == 0)
        return 0;

    if (length > 4096 || !pointer_ok((unsigned int)buffer, length))
        return -1;

    if (fd == STDOUT_FD)
    {
        ktrace("write: fd 1 = screen -> display driver -> VGA memory");

        for (i = 0; i < length; i++)
            print_char(buffer[i]);

        return (int)length;
    }

    if (fd >= FIRST_FILE_DESCRIPTOR)
    {
        ktrace("write: fd >= 3 -> file system (checks the open-file table)");

        return filesystem_fd_write(fd, buffer, (int)length);
    }

    return -1;
}


/* ==================================================
 * SERVICE: read(fd, buffer, size)
 * ================================================== */

static int service_read_console(char *buffer, unsigned int size)
{
    ktrace("read: fd 0 = keyboard -> hlt until IRQ1 brings keys");

    read_buffer = buffer;
    read_capacity = size;
    read_length = 0;
    read_complete = 0;

    read_buffer[0] = '\0';

    read_active = 1;

    if (trace_enabled)
    {
        set_text_color(0x0F);
        print("  keyboard> ");
        set_text_color(COLOR_NORMAL);
    }

    /*
     * The interrupt gate disables CPU interrupts.
     * Temporarily enable them while waiting so
     * keyboard IRQ1 can deliver characters.
     */
    while (!read_complete)
    {
        __asm__ volatile ("sti; hlt; cli");
    }

    read_active = 0;

    {
        int count = (int)read_length;

        read_buffer = 0;
        read_capacity = 0;

        return count;
    }
}

static int service_read(int fd, char *buffer, unsigned int size)
{
    if (size == 0 || size > 4096 ||
        !pointer_ok((unsigned int)buffer, size))
        return -1;

    if (fd == STDIN_FD)
        return service_read_console(buffer, size);

    if (fd >= FIRST_FILE_DESCRIPTOR)
    {
        ktrace("read: fd >= 3 -> file system (checks the open-file table)");

        return filesystem_fd_read(fd, buffer, (int)size);
    }

    return -1;
}


/* ==================================================
 * SERVICE: open(name, flags) / close(fd)
 * ================================================== */

static int service_open(char *name, int flags)
{
    int fd;

    if (safe_string_length(name, MAX_FILENAME - 1) <= 0)
        return -1;

    if (filesystem_find_file(name) == -1)
    {
        if (!(flags & O_CREATE))
        {
            ktrace("open: file not found (no O_CREATE flag) -> -1");
            return -1;
        }

        if (filesystem_create_quiet(name) < 0)
            return -1;

        ktrace("open: file did not exist -> created (O_CREATE)");
    }

    fd = filesystem_open_fd(name);

    if (fd >= 0)
        ktrace_number("open: slot allocated in open-file table, fd = ", fd, "");

    return fd;
}

static int service_close(int fd)
{
    int result = filesystem_close_fd(fd);

    if (result == 0)
        ktrace_number("close: fd ", fd, " released in open-file table");
    else
        ktrace_number("close: fd ", fd, " is not open -> rejected");

    return result;
}


/* ==================================================
 * SERVICE: malloc(size) / free(pointer)
 * ================================================== */

static int service_malloc(unsigned int size)
{
    void *block = heap_alloc(size, process_current_pid());

    if (block == 0)
    {
        ktrace("malloc: no block large enough (or size is 0) -> NULL");
        return 0;
    }

    ktrace_hex("malloc: first-fit block found at ", (unsigned int)block, "");

    return (int)block;
}

static int service_free(unsigned int pointer)
{
    int result = heap_free((void *)pointer);

    if (result == 0)
        ktrace_hex("free: block at ", pointer, " returned to the heap");
    else if (result == HEAP_ERR_DOUBLE)
        ktrace_hex("free: DOUBLE FREE detected at ", pointer, " -> rejected");
    else
        ktrace_hex("free: ", pointer, " is not a heap block -> rejected");

    return result;
}


/* ==================================================
 * SERVICE: fork()
 *
 * The child gets a COPY of the parent's stack (so its local variables
 * start with the parent's values but are independent afterwards) and a
 * stack frame that makes it "return" from this very system call with
 * EAX = 0.  The parent returns the child's PID.
 * ================================================== */

static int service_fork(struct SyscallRegisters *registers)
{
    struct PCB *parent;
    struct PCB *child;
    int child_pid;

    unsigned int old_start;
    unsigned int old_top;
    unsigned int size;
    unsigned int base;
    unsigned int new_start;
    unsigned int delta;
    unsigned int i;
    unsigned int *sp;
    struct SyscallRegisters *child_registers;

    parent = process_current();

    if (parent == 0)
        return -1;

    old_start = (unsigned int)registers;
    old_top = parent->stack_top;

    if (old_top <= old_start)
        return -1;

    size = old_top - old_start;

    /* leave at least 1 KB of the new stack free for the child to run */
    if (size > STACK_BYTES - 1024)
        return -1;

    child_pid = process_create_child("fork-child", parent->pid);

    if (child_pid < 0)
    {
        ktrace("fork: process table is full -> -1");
        return -1;
    }

    child = process_get(child_pid);

    base = (unsigned int)alloc_contiguous_frames(STACK_FRAMES);

    if (base == 0)
    {
        process_discard(child);
        ktrace("fork: out of memory for the child's stack -> -1");
        return -1;
    }

    child->stack_base = base;
    child->stack_top = base + STACK_BYTES;

    new_start = child->stack_top - size;
    delta = new_start - old_start;

    /* 1. copy the parent's live stack into the child's stack */
    for (i = 0; i < size; i++)
        ((unsigned char *)new_start)[i] = ((unsigned char *)old_start)[i];

    child_registers = (struct SyscallRegisters *)new_start;

    /* 2. fork() returns 0 in the child */
    child_registers->eax = 0;

    /*
     * 3. The copied stack still holds saved-EBP values that point into the
     *    PARENT's stack.  Walk the EBP chain in the copy and shift every
     *    link by `delta` so the child's frames link to the child's stack.
     */
    if (child_registers->ebp >= old_start &&
        child_registers->ebp < old_top)
        child_registers->ebp += delta;

    {
        unsigned int frame = child_registers->ebp;
        int guard = 0;

        while (guard < 64 &&
               frame >= new_start &&
               frame + 4 <= child->stack_top)
        {
            unsigned int saved = *(unsigned int *)frame;

            if (saved >= old_start && saved < old_top)
            {
                *(unsigned int *)frame = saved + delta;
                frame = saved + delta;
            }
            else
            {
                break;
            }

            guard++;
        }
    }

    /*
     * 4. Build the frame that switch_context() will "return" through:
     *       edi esi ebx ebp | fork_child_return | <copied pusha frame>
     */
    sp = (unsigned int *)new_start;

    *(--sp) = (unsigned int)fork_child_return;
    *(--sp) = 0;                       /* ebp */
    *(--sp) = 0;                       /* ebx */
    *(--sp) = 0;                       /* esi */
    *(--sp) = 0;                       /* edi */

    child->esp = (unsigned int)sp;
    child->has_context = 1;
    child->state = PROCESS_READY;

    ktrace_number("fork: new PCB created, child PID = ", child_pid, "");
    ktrace_number("fork: parent stack copied into child stack (", (int)size, " bytes)");
    ktrace_number("fork: child resumes with EAX = 0; parent gets PID ", child_pid, "");

    return child_pid;
}


/* ==================================================
 * SERVICE: exit(code)
 * ================================================== */

static int service_exit(int code)
{
    struct PCB *me;
    struct PCB *init;
    int freed;
    int woke;

    me = process_current();

    if (me == 0)
        return -1;

    /* init (the shell) must stay alive, otherwise nothing could run. */
    if (me->pid == SHELL_PID)
    {
        ktrace("exit: PID 1 is init (the shell) and cannot exit -> -1");
        return -1;
    }

    ktrace_number("exit: PID ", me->pid, " is terminating");

    /* 1. give back the heap memory the process still owns */
    freed = heap_free_owner(me->pid);

    if (freed > 0)
        ktrace_number("exit: reclaimed ", freed, " heap block(s) never freed");

    /* 2. become a ZOMBIE: keep the exit code until the parent wait()s */
    woke = process_become_zombie(me, code);

    ktrace_number("exit: state -> ZOMBIE, exit code = ", code, "");

    if (woke)
        ktrace_number("exit: parent PID ", me->ppid, " was blocked in wait() -> READY");

    /*
     * 3. We are still running ON this process's stack, so it cannot be
     *    freed yet.  Remember it; it is released right after the switch.
     */
    process_defer_stack_free(me->stack_base);
    me->stack_base = 0;

    ktrace("exit: CPU handed to the next READY process (stack is dead)");

    /* 4. run somebody else - this call never returns */
    if (process_switch_to_next() < 0)
    {
        init = process_get(SHELL_PID);

        if (init != 0 && init->state == PROCESS_WAITING)
            init->state = PROCESS_READY;

        if (process_switch_to_next() < 0)
        {
            print("\nKERNEL PANIC: no runnable process after exit()\n");

            while (1)
                __asm__ volatile ("cli; hlt");
        }
    }

    return 0;
}


/* ==================================================
 * SERVICE: wait(pid, &status)
 * ================================================== */

static int service_wait(int pid, int *status)
{
    struct PCB *me;
    struct PCB *child;
    int i;
    int found_alive;
    int child_pid;
    int code;

    me = process_current();

    if (me == 0)
        return -1;

    if (status != 0 && !pointer_ok((unsigned int)status, 4))
        return -1;

    for (;;)
    {
        found_alive = 0;

        for (i = 0; i < MAX_PROCESSES; i++)
        {
            child = &process_table[i];

            if (child->pid == -1 ||
                child->ppid != me->pid ||
                child->state == PROCESS_TERMINATED)
                continue;

            if (pid != -1 && child->pid != pid)
                continue;

            if (child->state == PROCESS_ZOMBIE)
            {
                child_pid = child->pid;
                code = child->exit_code;

                process_reap(child);

                if (status != 0)
                    *status = code;

                ktrace_number("wait: reaped zombie PID ", child_pid, " (slot freed)");

                return child_pid;
            }

            found_alive = 1;
        }

        if (!found_alive)
        {
            ktrace("wait: no such child -> -1");
            return -1;
        }

        /* Child still alive: block, and let the child run. */
        me->state = PROCESS_WAITING;
        me->waiting_for = pid;

        ktrace_number("wait: PID ", me->pid, " -> WAITING, scheduler picks another process");

        if (process_switch_to_next() < 0)
        {
            me->state = PROCESS_RUNNING;
            me->waiting_for = -1;
            ktrace("wait: nothing else can run -> -1");
            return -1;
        }

        /* Woken up by a child's exit(): look again. */
        me->waiting_for = -1;

        ktrace_number("wait: PID ", me->pid, " is RUNNING again");
    }
}


/* ==================================================
 * SERVICE: yield()
 * ================================================== */

static int service_yield(void)
{
    struct PCB *me = process_current();

    if (me == 0)
        return -1;

    me->state = PROCESS_READY;

    ktrace_number("yield: PID ", me->pid, " -> READY, scheduler picks the next process");

    if (process_switch_to_next() < 0)
        me->state = PROCESS_RUNNING;

    return 0;
}


/* ==================================================
 * SERVICE: exec(name)
 *
 * Replaces the calling process's program with another one.  On success
 * it NEVER returns: the old stack frames are thrown away and the new
 * program starts on a clean stack.  It only returns (-1) on failure.
 * ================================================== */

/* Runs the new program and then exits (like crt0 calling exit(main())). */
void exec_trampoline(void (*entry)(void))
{
    entry();

    syscall_exit(0);

    while (1)
        __asm__ volatile ("hlt");
}

static int service_exec(char *name)
{
    struct PCB *me;
    struct Program *program;
    int length;
    int i;
    int freed;

    length = safe_string_length(name, MAX_FILENAME - 1);

    if (length <= 0)
        return -1;

    me = process_current();

    if (me == 0)
        return -1;

    if (me->pid == SHELL_PID)
    {
        ktrace("exec: refused - it would destroy init (the shell)");
        return -1;
    }

    program = program_find(name);

    if (program == 0)
    {
        ktrace("exec: no such program -> -1, caller keeps running");
        return -1;
    }

    ktrace("exec: program found -> replacing the process image");

    /* the old image's heap memory is gone */
    freed = heap_free_owner(me->pid);

    if (freed > 0)
        ktrace_number("exec: released ", freed, " heap block(s) of the old image");

    /* same PID, new name (visible in `ps`) */
    for (i = 0; program->name[i] != '\0' && i < 31; i++)
        me->name[i] = program->name[i];

    me->name[i] = '\0';

    ktrace("exec: old stack discarded, jumping to new program");

    /* the new program's own output should not be buried in trace lines */
    trace_enabled = 0;

    exec_jump(program->entry, me->stack_top);

    return -1;                           /* not reached */
}


/* ==================================================
 * SYSTEM CALL DISPATCHER  (called from isr.asm)
 *
 * EAX = system call number
 * EBX = first argument
 * ECX = second argument
 * EDX = third argument
 * ================================================== */

void syscall_interrupt_handler_main(
    struct SyscallRegisters *registers
)
{
    int result = -1;
    unsigned int number;

    if (registers == 0)
        return;

    /* free the stack of a process that exited just before we got here */
    process_reclaim_pending();

    software_interrupt_count++;

    number = registers->eax;

    if (number < SYSCALL_COUNT)
        call_counts[number]++;

    trace_enter(registers);

    switch (number)
    {
        case SYS_NOP:
            result = 0;
            break;

        case SYS_WRITE:
            result = service_write((int)registers->ebx,
                                   (char *)registers->ecx,
                                   registers->edx);
            break;

        case SYS_READ:
            result = service_read((int)registers->ebx,
                                  (char *)registers->ecx,
                                  registers->edx);
            break;

        case SYS_OPEN:
            result = service_open((char *)registers->ebx,
                                   (int)registers->ecx);
            break;

        case SYS_CLOSE:
            result = service_close((int)registers->ebx);
            break;

        case SYS_EXIT:
            result = service_exit((int)registers->ebx);
            break;

        case SYS_FORK:
            result = service_fork(registers);
            break;

        case SYS_EXEC:
            result = service_exec((char *)registers->ebx);
            break;

        case SYS_MALLOC:
            result = service_malloc(registers->ebx);
            break;

        case SYS_FREE:
            result = service_free(registers->ebx);
            break;

        case SYS_WAIT:
            result = service_wait((int)registers->ebx,
                                  (int *)registers->ecx);
            break;

        case SYS_GETPID:
            result = process_current_pid();
            break;

        case SYS_YIELD:
            result = service_yield();
            break;

        default:
            ktrace("unknown system call number -> -1");
            result = -1;
            break;
    }

    trace_return(result);

    registers->eax = (unsigned int)result;
}


/* ==================================================
 * USER-SIDE WRAPPERS
 *
 * Every wrapper is just "load registers, int 0x30".
 * The handler restores EBX/ECX/EDX itself (popa), so only EAX changes.
 * ================================================== */

static int do_syscall(unsigned int number,
                      unsigned int arg1,
                      unsigned int arg2,
                      unsigned int arg3)
{
    int result;

    __asm__ volatile (
        "int $0x30"
        : "=a"(result)
        : "0"(number), "b"(arg1), "c"(arg2), "d"(arg3)
        : "memory", "cc"
    );

    return result;
}

static unsigned int string_length(char *text)
{
    unsigned int length = 0;

    while (text[length] != '\0')
        length++;

    return length;
}

int syscall_nop(void)
{
    return do_syscall(SYS_NOP, 0, 0, 0);
}

int syscall_write_fd(int fd, char *buffer, unsigned int length)
{
    return do_syscall(SYS_WRITE, (unsigned int)fd,
                      (unsigned int)buffer, length);
}

int syscall_write(char *text)
{
    if (text == 0)
        return -1;

    return syscall_write_fd(STDOUT_FD, text, string_length(text));
}

int syscall_read_fd(int fd, char *buffer, unsigned int size)
{
    return do_syscall(SYS_READ, (unsigned int)fd,
                      (unsigned int)buffer, size);
}

int syscall_read(char *buffer, unsigned int size)
{
    return syscall_read_fd(STDIN_FD, buffer, size);
}

int syscall_open_flags(char *name, int flags)
{
    return do_syscall(SYS_OPEN, (unsigned int)name,
                      (unsigned int)flags, 0);
}

int syscall_open(char *name)
{
    return syscall_open_flags(name, 0);
}

int syscall_close(int fd)
{
    return do_syscall(SYS_CLOSE, (unsigned int)fd, 0, 0);
}

void syscall_exit(int code)
{
    do_syscall(SYS_EXIT, (unsigned int)code, 0, 0);
}

int syscall_fork(void)
{
    return do_syscall(SYS_FORK, 0, 0, 0);
}

int syscall_exec(char *name)
{
    return do_syscall(SYS_EXEC, (unsigned int)name, 0, 0);
}

void *syscall_malloc(unsigned int size)
{
    return (void *)do_syscall(SYS_MALLOC, size, 0, 0);
}

int syscall_free(void *pointer)
{
    return do_syscall(SYS_FREE, (unsigned int)pointer, 0, 0);
}

int syscall_wait(int pid, int *status)
{
    return do_syscall(SYS_WAIT, (unsigned int)pid,
                      (unsigned int)status, 0);
}

int syscall_getpid(void)
{
    return do_syscall(SYS_GETPID, 0, 0, 0);
}

int syscall_yield(void)
{
    return do_syscall(SYS_YIELD, 0, 0, 0);
}
