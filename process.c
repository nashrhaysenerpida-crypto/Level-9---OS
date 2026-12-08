#include "process.h"
#include "memory.h"

// Functions provided by kernel.c
extern void print(char *text);
extern void print_number(int number);

// Context switch (isr.asm): saves callee-saved regs + ESP, loads the next.
extern void switch_context(unsigned int *save_esp, unsigned int new_esp);

// ==================================================
// PROCESS TABLE
// ==================================================

struct PCB process_table[MAX_PROCESSES];

int process_count = 0;
int current_pid = -1;

static int next_pid = 1;                 /* PIDs are never re-used */
static unsigned int pending_stack_free = 0;


// ==================================================
// COPY STRING
// ==================================================

void copy_string(char *destination, char *source)
{
    int i = 0;

    while (source[i] != '\0' && i < 31)
    {
        destination[i] = source[i];
        i++;
    }

    destination[i] = '\0';
}


// ==================================================
// COUNT LIVE PROCESSES
// (FIX: the old process_count was incremented on create but
//  never decremented, so after 8 create/kill cycles the
//  system could not create any process again.)
// ==================================================

static void process_recount(void)
{
    int i;

    process_count = 0;

    for (i = 0; i < MAX_PROCESSES; i++)
    {
        if (process_table[i].pid != -1 &&
            process_table[i].state != PROCESS_TERMINATED)
        {
            process_count++;
        }
    }
}


static void process_clear_slot(int i)
{
    process_table[i].pid = -1;
    process_table[i].state = PROCESS_TERMINATED;
    process_table[i].name[0] = '\0';
    process_table[i].esp = 0;
    process_table[i].ebp = 0;
    process_table[i].eip = 0;
    process_table[i].ppid = 0;
    process_table[i].exit_code = 0;
    process_table[i].waiting_for = -1;
    process_table[i].has_context = 0;
    process_table[i].stack_base = 0;
    process_table[i].stack_top = 0;
}


// ==================================================
// INITIALIZE PROCESS MANAGER
// ==================================================

void process_init()
{
    int i;

    process_count = 0;
    current_pid = -1;
    next_pid = 1;
    pending_stack_free = 0;

    for (i = 0; i < MAX_PROCESSES; i++)
    {
        process_clear_slot(i);
    }

    // Create the shell process (PID 1, "init")
    process_create("shell");

    // Shell is currently running on the boot stack (top = 0x90000)
    process_table[0].state = PROCESS_RUNNING;
    process_table[0].has_context = 1;
    process_table[0].stack_top = 0x90000;

    current_pid = process_table[0].pid;
}


// ==================================================
// LOOKUP HELPERS
// ==================================================

struct PCB *process_get(int pid)
{
    int i;

    if (pid <= 0)
    {
        return 0;
    }

    for (i = 0; i < MAX_PROCESSES; i++)
    {
        if (process_table[i].pid == pid &&
            process_table[i].state != PROCESS_TERMINATED)
        {
            return &process_table[i];
        }
    }

    return 0;
}

struct PCB *process_current(void)
{
    return process_get(current_pid);
}

int process_current_pid(void)
{
    return current_pid;
}


// ==================================================
// CREATE PROCESS
// ==================================================

int process_create_child(char *name, int ppid)
{
    int i;

    for (i = 0; i < MAX_PROCESSES; i++)
    {
        if (process_table[i].pid == -1 ||
            process_table[i].state == PROCESS_TERMINATED)
        {
            process_clear_slot(i);

            process_table[i].pid = next_pid++;

            copy_string(
                process_table[i].name,
                name
            );

            process_table[i].ppid = ppid;

            // NEW -> READY
            process_table[i].state = PROCESS_NEW;
            process_table[i].state = PROCESS_READY;

            process_recount();

            return process_table[i].pid;
        }
    }

    return -1;
}

int process_create(char *name)
{
    return process_create_child(name, 0);
}


// ==================================================
// RELEASE A PROCESS SLOT
// ==================================================

void process_reap(struct PCB *process)
{
    int i = (int)(process - process_table);

    if (i < 0 || i >= MAX_PROCESSES)
    {
        return;
    }

    process_clear_slot(i);
    process_recount();
}

void process_discard(struct PCB *process)
{
    if (process->stack_base != 0)
    {
        free_contiguous_frames((void *)process->stack_base,
                               STACK_FRAMES);
    }

    process_reap(process);
}


// ==================================================
// TERMINATE PROCESS  (used by the shell "kill" command)
// ==================================================

int process_terminate(int pid)
{
    struct PCB *process;
    struct PCB *parent;
    int i;

    process = process_get(pid);

    if (process == 0)
    {
        return -1;
    }

    // The shell is init and the running process cannot kill itself here.
    if (pid == SHELL_PID || pid == current_pid)
    {
        return -2;
    }

    // Give the process's memory back.
    heap_free_owner(pid);

    if (process->stack_base != 0)
    {
        free_contiguous_frames((void *)process->stack_base,
                               STACK_FRAMES);
        process->stack_base = 0;
    }

    process->has_context = 0;

    // Children of the victim are adopted by init; their zombies are reaped.
    for (i = 0; i < MAX_PROCESSES; i++)
    {
        if (process_table[i].pid != -1 &&
            process_table[i].ppid == pid)
        {
            if (process_table[i].state == PROCESS_ZOMBIE)
            {
                process_clear_slot(i);
            }
            else
            {
                process_table[i].ppid = SHELL_PID;
            }
        }
    }

    parent = process_get(process->ppid);

    if (parent != 0)
    {
        // Real child: becomes a zombie so wait() can report it.
        process->state = PROCESS_ZOMBIE;
        process->exit_code = -9;

        if (parent->state == PROCESS_WAITING &&
            (parent->waiting_for == -1 ||
             parent->waiting_for == pid))
        {
            parent->state = PROCESS_READY;
        }
    }
    else
    {
        process->state = PROCESS_TERMINATED;
    }

    process_recount();

    return 0;
}


// ==================================================
// EXIT BOOKKEEPING  (used by the exit() system call)
// ==================================================

int process_become_zombie(struct PCB *process, int code)
{
    struct PCB *parent;
    int i;
    int woke = 0;

    // Children of the exiting process are adopted by init.
    for (i = 0; i < MAX_PROCESSES; i++)
    {
        if (process_table[i].pid != -1 &&
            process_table[i].ppid == process->pid)
        {
            if (process_table[i].state == PROCESS_ZOMBIE)
            {
                process_clear_slot(i);
            }
            else if (process_table[i].state != PROCESS_TERMINATED)
            {
                process_table[i].ppid = SHELL_PID;
            }
        }
    }

    process->state = PROCESS_ZOMBIE;
    process->exit_code = code;
    process->has_context = 0;

    parent = process_get(process->ppid);

    if (parent != 0 &&
        parent->state == PROCESS_WAITING &&
        (parent->waiting_for == -1 ||
         parent->waiting_for == process->pid))
    {
        parent->state = PROCESS_READY;
        woke = 1;
    }

    process_recount();

    return woke;
}


// ==================================================
// CHANGE PROCESS STATE
// ==================================================

void process_set_state(int pid, int state)
{
    int i;

    for (i = 0; i < MAX_PROCESSES; i++)
    {
        if (process_table[i].pid == pid)
        {
            process_table[i].state = state;

            return;
        }
    }
}


// ==================================================
// PROCESS STATE NAME
// ==================================================

char *process_state_name(int state)
{
    if (state == PROCESS_NEW)
    {
        return "NEW";
    }

    if (state == PROCESS_READY)
    {
        return "READY";
    }

    if (state == PROCESS_RUNNING)
    {
        return "RUNNING";
    }

    if (state == PROCESS_WAITING)
    {
        return "WAITING";
    }

    if (state == PROCESS_TERMINATED)
    {
        return "TERMINATED";
    }

    if (state == PROCESS_ZOMBIE)
    {
        return "ZOMBIE";
    }

    return "UNKNOWN";
}


// ==================================================
// REAL CONTEXT SWITCHING  (Level 9)
// ==================================================

void process_defer_stack_free(unsigned int stack_base)
{
    pending_stack_free = stack_base;
}

void process_reclaim_pending(void)
{
    if (pending_stack_free != 0)
    {
        free_contiguous_frames((void *)pending_stack_free,
                               STACK_FRAMES);
        pending_stack_free = 0;
    }
}

int process_switch_to_next(void)
{
    struct PCB *current;
    struct PCB *next = 0;
    int start;
    int k;
    int index;

    current = process_get(current_pid);

    if (current == 0)
    {
        return -1;
    }

    start = (int)(current - process_table);

    // Round robin: look at every slot after the current one, and
    // finally at the current one itself (that is what yield() needs).
    for (k = 1; k <= MAX_PROCESSES; k++)
    {
        index = (start + k) % MAX_PROCESSES;

        if (process_table[index].pid != -1 &&
            process_table[index].state == PROCESS_READY &&
            process_table[index].has_context)
        {
            next = &process_table[index];
            break;
        }
    }

    if (next == 0)
    {
        return -1;
    }

    if (next == current)
    {
        current->state = PROCESS_RUNNING;
        return 0;
    }

    next->state = PROCESS_RUNNING;
    current_pid = next->pid;

    // Save our stack pointer, load the next process's stack pointer.
    switch_context(&current->esp, next->esp);

    // We only get here again when somebody switched back to us.
    process_reclaim_pending();

    return 0;
}


// ==================================================
// CONTEXT SWITCH  (legacy state-only helper, unused)
// ==================================================

void process_context_switch(int old_pid, int new_pid)
{
    int i;

    for (i = 0; i < MAX_PROCESSES; i++)
    {
        if (process_table[i].pid == old_pid)
        {
            if (process_table[i].state ==
                PROCESS_RUNNING)
            {
                process_table[i].state =
                    PROCESS_READY;
            }

            break;
        }
    }

    for (i = 0; i < MAX_PROCESSES; i++)
    {
        if (process_table[i].pid == new_pid)
        {
            process_table[i].state =
                PROCESS_RUNNING;

            current_pid = new_pid;

            return;
        }
    }
}


// ==================================================
// SIMPLE SCHEDULER (legacy, unused)
// ==================================================

void process_schedule()
{
    int i;

    for (i = 0; i < MAX_PROCESSES; i++)
    {
        if (process_table[i].pid != -1 &&
            process_table[i].state ==
            PROCESS_READY)
        {
            process_context_switch(
                current_pid,
                process_table[i].pid
            );

            return;
        }
    }
}


// ==================================================
// DISPLAY PROCESS TABLE
// ==================================================

static void print_padded_number(int number, int width)
{
    int digits = 1;
    int copy = number;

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

    print_number(number);

    while (digits < width)
    {
        print(" ");
        digits++;
    }
}

static void print_padded_text(char *text, int width)
{
    int length = 0;

    while (text[length] != '\0')
    {
        length++;
    }

    print(text);

    while (length < width)
    {
        print(" ");
        length++;
    }
}

void process_list()
{
    int i;

    print("\nPID   PPID  STATE       NAME\n");
    print("--------------------------------\n");

    for (i = 0; i < MAX_PROCESSES; i++)
    {
        if (process_table[i].pid != -1 &&
            process_table[i].state !=
            PROCESS_TERMINATED)
        {
            print_padded_number(process_table[i].pid, 6);
            print_padded_number(process_table[i].ppid, 6);

            print_padded_text(
                process_state_name(
                    process_table[i].state
                ),
                12
            );

            print(process_table[i].name);

            print("\n");
        }
    }
}
