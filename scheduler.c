#include "scheduler.h"

// Functions provided by kernel.c
extern void print(char *text);
extern void print_number(int number);


// ==================================================
// PROCESS TABLE
// ==================================================

struct ScheduleProcess schedule_table[MAX_SCHEDULE_PROCESSES];

int schedule_count = 0;


// ==================================================
// SCHEDULER INITIALIZATION
// ==================================================

void scheduler_init()
{
    schedule_count = 3;

    // Process 1
    schedule_table[0].pid = 1;
    schedule_table[0].burst = 10;
    schedule_table[0].priority = 2;
    schedule_table[0].queue = 1;

    // Process 2
    schedule_table[1].pid = 2;
    schedule_table[1].burst = 5;
    schedule_table[1].priority = 1;
    schedule_table[1].queue = 1;

    // Process 3
    schedule_table[2].pid = 3;
    schedule_table[2].burst = 8;
    schedule_table[2].priority = 3;
    schedule_table[2].queue = 2;
}


// ==================================================
// DISPLAY PROCESS LIST
// ==================================================

void schedule_process_list()
{
    int i;

    print("\nPID    BURST    PRIORITY\n");
    print("------------------------\n");

    for (i = 0; i < schedule_count; i++)
    {
        print_number(schedule_table[i].pid);

        print("      ");

        print_number(schedule_table[i].burst);

        print("       ");

        print_number(schedule_table[i].priority);

        print("\n");
    }
}


// ==================================================
// FCFS
// ==================================================

void schedule_fcfs()
{
    int i;
    int time = 0;

    print("\nFCFS Scheduling\n");

    print("Gantt Chart\n");

    print("| ");

    for (i = 0; i < schedule_count; i++)
    {
        print("P");
        print_number(schedule_table[i].pid);
        print(" | ");
    }

    print("\n");

    print_number(time);

    for (i = 0; i < schedule_count; i++)
    {
        time += schedule_table[i].burst;

        print("      ");
        print_number(time);
    }

    print("\n");
}


// ==================================================
// SJF
// ==================================================

void schedule_sjf()
{
    int order[3];

    int i;
    int j;
    int temp;

    int time = 0;

    order[0] = 0;
    order[1] = 1;
    order[2] = 2;

    // Sort by burst time
    for (i = 0; i < 3; i++)
    {
        for (j = i + 1; j < 3; j++)
        {
            if (schedule_table[order[j]].burst <
                schedule_table[order[i]].burst)
            {
                temp = order[i];

                order[i] = order[j];

                order[j] = temp;
            }
        }
    }

    print("\nSJF Scheduling\n");

    print("Gantt Chart\n");

    print("| ");

    for (i = 0; i < 3; i++)
    {
        print("P");
        print_number(
            schedule_table[order[i]].pid
        );

        print(" | ");
    }

    print("\n");

    print_number(time);

    for (i = 0; i < 3; i++)
    {
        time +=
            schedule_table[order[i]].burst;

        print("      ");

        print_number(time);
    }

    print("\n");
}


// ==================================================
// ROUND ROBIN
// ==================================================

void schedule_rr()
{
    int remaining[3];
    int i;
    int finished;
    int time = 0;
    int quantum = 4;
    int run_time;

    remaining[0] = 10;
    remaining[1] = 5;
    remaining[2] = 8;

    print("\nRound Robin Scheduling\n");

    print("Time Quantum: ");
    print_number(quantum);
    print("\n");

    print("Gantt Chart\n");

    /* Process labels */
    print("| ");

    while (1)
    {
        finished = 1;

        for (i = 0; i < 3; i++)
        {
            if (remaining[i] > 0)
            {
                finished = 0;

                print("P");
                print_number(schedule_table[i].pid);
                print(" | ");

                if (remaining[i] > quantum)
                    run_time = quantum;
                else
                    run_time = remaining[i];

                remaining[i] -= run_time;
                time += run_time;
            }
        }

        if (finished)
            break;
    }

    print("\n");

    /*
     * Display the time points
     * 0 -> 4 -> 8 -> ...
     */
    print("0");

    time = 0;

    remaining[0] = 10;
    remaining[1] = 5;
    remaining[2] = 8;

    while (1)
    {
        finished = 1;

        for (i = 0; i < 3; i++)
        {
            if (remaining[i] > 0)
            {
                finished = 0;

                if (remaining[i] > quantum)
                    run_time = quantum;
                else
                    run_time = remaining[i];

                remaining[i] -= run_time;
                time += run_time;

                print("      ");
                print_number(time);
            }
        }

        if (finished)
            break;
    }

    print("\n");
}


// ==================================================
// PRIORITY SCHEDULING
// ==================================================

void schedule_priority()
{
    int order[3];

    int i;
    int j;
    int temp;

    int time = 0;

    order[0] = 0;
    order[1] = 1;
    order[2] = 2;

    // Lower number = higher priority
    for (i = 0; i < 3; i++)
    {
        for (j = i + 1; j < 3; j++)
        {
            if (schedule_table[order[j]].priority <
                schedule_table[order[i]].priority)
            {
                temp = order[i];

                order[i] = order[j];

                order[j] = temp;
            }
        }
    }

    print("\nPriority Scheduling\n");

    print("Gantt Chart\n");

    print("| ");

    for (i = 0; i < 3; i++)
    {
        print("P");

        print_number(
            schedule_table[order[i]].pid
        );

        print(" | ");
    }

    print("\n");

    print_number(time);

    for (i = 0; i < 3; i++)
    {
        time +=
            schedule_table[order[i]].burst;

        print("      ");

        print_number(time);
    }

    print("\n");
}


// ==================================================
// MULTILEVEL QUEUE
// ==================================================

void schedule_mlq()
{
    int i;
    int time = 0;

    print("\nMultilevel Queue Scheduling\n");

    print("Queue 1 -> Priority Processes\n");
    print("Queue 2 -> Normal Processes\n");

    print("Gantt Chart\n");

    print("| ");

    // Queue 1
    for (i = 0; i < 3; i++)
    {
        if (schedule_table[i].queue == 1)
        {
            print("P");

            print_number(
                schedule_table[i].pid
            );

            print(" | ");

            time +=
                schedule_table[i].burst;
        }
    }

    // Queue 2
    for (i = 0; i < 3; i++)
    {
        if (schedule_table[i].queue == 2)
        {
            print("P");

            print_number(
                schedule_table[i].pid
            );

            print(" | ");

            time +=
                schedule_table[i].burst;
        }
    }

    print("\n");

    print("End Time: ");

    print_number(time);

    print("\n");
}


// ==================================================
// MULTILEVEL FEEDBACK QUEUE
// ==================================================

void schedule_mlfq()
{
    int remaining[3];
    int queue[3];

    int quantum[3];

    int finished;
    int i;
    int time = 0;
    int run_time;

    /*
     * MLFQ:
     *
     * Queue 0 = Highest Priority, Quantum 2
     * Queue 1 = Medium Priority, Quantum 4
     * Queue 2 = Lowest Priority, Quantum 8
     */

    quantum[0] = 2;
    quantum[1] = 4;
    quantum[2] = 8;

    /*
     * Initial burst times
     */
    remaining[0] = 10;
    remaining[1] = 5;
    remaining[2] = 8;

    /*
     * All processes start in the highest-priority queue
     */
    queue[0] = 0;
    queue[1] = 0;
    queue[2] = 0;

    print("\nMultilevel Feedback Queue\n");

    print("Queue 0: Highest Priority, Quantum = 2\n");
    print("Queue 1: Medium Priority, Quantum = 4\n");
    print("Queue 2: Lowest Priority, Quantum = 8\n");

    print("\nInitial Queue Assignment\n");

    for (i = 0; i < 3; i++)
    {
        print("P");
        print_number(schedule_table[i].pid);
        print(" -> Queue ");
        print_number(queue[i]);
        print("\n");
    }

    print("\nGantt Chart\n");
    print("| ");

    while (1)
    {
        finished = 1;

        /*
         * Always search from the highest-priority
         * queue to the lowest-priority queue.
         */
        for (int current_queue = 0;
             current_queue < 3;
             current_queue++)
        {
            for (i = 0; i < 3; i++)
            {
                if (remaining[i] > 0 &&
                    queue[i] == current_queue)
                {
                    finished = 0;

                    /*
                     * Process receives the quantum
                     * assigned to its current queue.
                     */
                    if (remaining[i] > quantum[current_queue])
                        run_time = quantum[current_queue];
                    else
                        run_time = remaining[i];

                    print("P");
                    print_number(schedule_table[i].pid);
                    print(" | ");

                    remaining[i] -= run_time;
                    time += run_time;

                    /*
                     * Process finished.
                     */
                    if (remaining[i] == 0)
                    {
                        print("\nP");
                        print_number(schedule_table[i].pid);
                        print(" completed at time ");
                        print_number(time);
                        print("\n");
                    }

                    /*
                     * Process used its entire quantum.
                     * Demote it to the next queue.
                     */
                    else if (run_time == quantum[current_queue])
                    {
                        if (current_queue < 2)
                        {
                            queue[i] = current_queue + 1;

                            print("\nP");
                            print_number(schedule_table[i].pid);
                            print(" moved from Queue ");
                            print_number(current_queue);
                            print(" to Queue ");
                            print_number(queue[i]);
                            print("\n");
                        }
                    }
                }
            }
        }

        if (finished)
            break;
    }

    print("\nEnd Time: ");
    print_number(time);
    print("\n");
}