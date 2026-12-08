#ifndef SYSCALL_DEMO_H
#define SYSCALL_DEMO_H

/*
 * Level 9 demonstration commands.
 *
 * Every demo shows, step by step, what the application asks for,
 * what the kernel does about it, and whether it worked (PASS/FAIL).
 */

void command_syscalls(void);               /* system call table + counters */
void command_systrace(char *argument);     /* on / off                     */
void command_heap(void);                   /* heap map                     */

void command_syswrite(void);
void command_sysread(void);
void command_sysfdtest(void);
void command_sysmalloc(void);
void command_sysfree(void);
void command_sysfork(void);
void command_sysexit(void);
void command_sysexec(void);

void command_sysdemo(void);                /* everything, with a report    */

int  syscall_exit_checked(void);           /* exit() from init, expects -1 */

#endif
