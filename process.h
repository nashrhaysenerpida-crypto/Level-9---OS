#ifndef PROCESS_H
#define PROCESS_H

#define MAX_PROCESSES 8

#define SHELL_PID 1                /* the shell is "init": it can never exit */

// Process states
#define PROCESS_NEW         0
#define PROCESS_READY       1
#define PROCESS_RUNNING     2
#define PROCESS_WAITING     3
#define PROCESS_TERMINATED  4
#define PROCESS_ZOMBIE      5      /* exited, waiting for parent's wait() */

/* Each forked process gets its own kernel stack of 2 contiguous frames. */
#define STACK_FRAMES 2
#define STACK_BYTES  (STACK_FRAMES * 4096)

// Process Control Block
struct PCB
{
    int pid;
    char name[32];
    int state;

    unsigned int esp;          /* saved stack pointer while not running   */
    unsigned int ebp;
    unsigned int eip;

    int ppid;                  /* parent PID (0 = none)                   */
    int exit_code;             /* valid when state == PROCESS_ZOMBIE      */
    int waiting_for;           /* PID this process waits for (-1 = any)   */
    int has_context;           /* 1 = can really be switched to           */
    unsigned int stack_base;   /* frames owned by this process (0 = none) */
    unsigned int stack_top;    /* highest stack address                   */
};

// Process manager
void process_init();

int process_create(char *name);
int process_create_child(char *name, int ppid);

/* 0 = ok, -1 = no such PID, -2 = protected (shell / running process) */
int process_terminate(int pid);

void process_set_state(int pid, int state);

void process_schedule();

void process_context_switch(int old_pid, int new_pid);

void process_list();

char *process_state_name(int state);

/* ----- Level 9 helpers used by the system-call layer ----- */
struct PCB *process_get(int pid);
struct PCB *process_current(void);
int  process_current_pid(void);

void process_reap(struct PCB *process);        /* free a zombie's slot   */
void process_discard(struct PCB *process);     /* undo a half-made child */

/* Switch the CPU to the next READY process (round robin).
 * Returns 0 once this process runs again, -1 if nothing else can run. */
int  process_switch_to_next(void);

/* Turn `process` into a ZOMBIE with the given exit code: children are
 * adopted by init, a parent blocked in wait() is made READY.
 * Returns 1 if a waiting parent was woken, else 0. */
int  process_become_zombie(struct PCB *process, int code);

/* Free the stack of a process that exited (done after switching away). */
void process_defer_stack_free(unsigned int stack_base);
void process_reclaim_pending(void);

#endif
