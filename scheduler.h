#ifndef SCHEDULER_H
#define SCHEDULER_H

#define MAX_SCHEDULE_PROCESSES 8

// Scheduling algorithms
#define SCHED_FCFS       1
#define SCHED_SJF        2
#define SCHED_RR         3
#define SCHED_PRIORITY   4
#define SCHED_MLQ        5
#define SCHED_MLFQ       6

// Process used for scheduling
struct ScheduleProcess
{
    int pid;
    int burst;
    int priority;
    int queue;
};

// Initialize demo processes
void scheduler_init();

// Run scheduling algorithms
void schedule_fcfs();
void schedule_sjf();
void schedule_rr();
void schedule_priority();
void schedule_mlq();
void schedule_mlfq();

// Display process information
void schedule_process_list();

#endif