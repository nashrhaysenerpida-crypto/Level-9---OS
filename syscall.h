#ifndef SYSCALL_H
#define SYSCALL_H

/*
 * ==================================================
 * MiniOS SYSTEM CALL INTERFACE   (software interrupt 0x30)
 *
 *   EAX = system call number        (returned value comes back in EAX)
 *   EBX = argument 1
 *   ECX = argument 2
 *   EDX = argument 3
 *
 *   write (fd, buffer, length)      -> bytes written, or -1
 *   read  (fd, buffer, size)        -> bytes read,    or -1
 *   open  (name, flags)             -> file descriptor, or -1
 *   close (fd)                      -> 0, or -1
 *   exit  (code)                    -> never returns
 *   fork  ()                        -> child PID in parent, 0 in child
 *   exec  (name)                    -> never returns on success, -1 on error
 *   malloc(size)                    -> pointer, or 0
 *   free  (pointer)                 -> 0, or negative error
 *   wait  (pid, &status)            -> PID of the reaped child, or -1
 *   getpid()                        -> current PID
 *   yield ()                        -> 0
 * ==================================================
 */

#define SYS_NOP    0
#define SYS_WRITE  1
#define SYS_READ   2
#define SYS_OPEN   3
#define SYS_CLOSE  4
#define SYS_EXIT   5
#define SYS_FORK   6
#define SYS_EXEC   7
#define SYS_MALLOC 8
#define SYS_FREE   9
#define SYS_WAIT   10
#define SYS_GETPID 11
#define SYS_YIELD  12

#define SYSCALL_COUNT 13

/* Standard descriptors */
#define STDIN_FD   0
#define STDOUT_FD  1

/* open() flags */
#define O_CREATE   1

struct SyscallRegisters
{
    unsigned int edi;
    unsigned int esi;
    unsigned int ebp;
    unsigned int esp;
    unsigned int ebx;
    unsigned int edx;
    unsigned int ecx;
    unsigned int eax;
};

void syscall_interrupt_handler_main(
    struct SyscallRegisters *registers
);

/* ---------------- user-side wrappers (execute int 0x30) ---------------- */

int  syscall_nop(void);

int  syscall_write(char *text);                       /* console, bytes written */
int  syscall_write_fd(int fd, char *buffer, unsigned int length);

int  syscall_read(char *buffer, unsigned int size);   /* console (keyboard)     */
int  syscall_read_fd(int fd, char *buffer, unsigned int size);

int  syscall_open(char *name);
int  syscall_open_flags(char *name, int flags);
int  syscall_close(int fd);

void syscall_exit(int code);
int  syscall_fork(void);
int  syscall_exec(char *name);

void *syscall_malloc(unsigned int size);
int  syscall_free(void *pointer);

int  syscall_wait(int pid, int *status);
int  syscall_getpid(void);
int  syscall_yield(void);

/* Called by the keyboard interrupt handler. */
int syscall_keyboard_input_char(char character);

/* ---------------- tracing / statistics (for demos) ---------------- */

void syscall_set_trace(int enabled);
int  syscall_get_trace(void);
unsigned int syscall_get_count(int number);
char *syscall_name(int number);

extern volatile unsigned int software_interrupt_count;

#endif
