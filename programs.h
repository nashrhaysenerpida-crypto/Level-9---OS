#ifndef PROGRAMS_H
#define PROGRAMS_H

/*
 * Built-in programs that exec() can load.  MiniOS has no program loader
 * for disk files yet, so a "program" is a function registered by name.
 * They are written like real user programs: they only talk to the kernel
 * through system calls.
 */
struct Program
{
    char *name;
    void (*entry)(void);
    char *description;
};

struct Program *program_find(char *name);
int             program_count(void);
struct Program *program_at(int index);

#endif
