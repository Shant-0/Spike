/*
 * ============================================================
 * File    : process.c
 * Project : Spike OS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Process Control Block and process-table implementation.
 * ============================================================
 */

#include "process.h"
#include "logger.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/* ============================================================
 * Internal Constants
 * ============================================================ */

#define FIRST_PID 1


/* ============================================================
 * Internal Helpers
 * ============================================================ */

/*
 * Find the array index belonging to a PID.
 *
 * The caller MUST hold table->lock.
 *
 * Returns:
 *
 *     index >= 0  if found
 *     -1          if not found
 */
static int find_process_index_locked(ProcessTable *table,
                                     int pid)
{
    if (table == NULL || pid <= 0)
    {
        return -1;
    }

    for (size_t i = 0; i < table->count; ++i)
    {
        if (table->processes[i].pid == pid)
        {
            return (int)i;
        }
    }

    return -1;
}


/*
 * Determine whether a process state represents an active
 * process.
 */
static int is_active_state(ProcessState state)
{
    return state != PROCESS_TERMINATED;
}


/*
 * Safely copy a process name.
 */
static void copy_process_name(char *destination,
                              size_t destination_size,
                              const char *source)
{
    if (destination == NULL || destination_size == 0)
    {
        return;
    }

    if (source == NULL)
    {
        destination[0] = '\0';
        return;
    }

    snprintf(destination,
             destination_size,
             "%s",
             source);
}


/* ============================================================
 * Initialization
 * ============================================================ */

ProcessTable *process_table_init(void)
{
    ProcessTable *table;

    table = calloc(1, sizeof(*table));

    if (table == NULL)
    {
        logger_log(
            LOG_ERROR,
            "Failed to allocate process table."
        );

        return NULL;
    }


    /*
     * Initialize the process-table mutex.
     */
    if (pthread_mutex_init(&table->lock, NULL) != 0)
    {
        logger_log(
            LOG_ERROR,
            "Failed to initialize process-table mutex."
        );

        free(table);

        return NULL;
    }


    table->count = 0;
    table->active_count = 0;
    table->next_pid = FIRST_PID;


    logger_log(
        LOG_INFO,
        "Process table initialized."
    );

    return table;
}


/* ============================================================
 * Shutdown
 * ============================================================ */

void process_table_shutdown(ProcessTable *table)
{
    if (table == NULL)
    {
        return;
    }


    /*
     * Mark all active processes as terminated.
     */
    pthread_mutex_lock(&table->lock);

    for (size_t i = 0; i < table->count; ++i)
    {
        PCB *process = &table->processes[i];

        if (process->state != PROCESS_TERMINATED)
        {
            process->state = PROCESS_TERMINATED;
            process->terminated_at = time(NULL);

            if (table->active_count > 0)
            {
                table->active_count--;
            }
        }
    }

    pthread_mutex_unlock(&table->lock);


    logger_log(
        LOG_INFO,
        "Process table shut down."
    );


    pthread_mutex_destroy(&table->lock);

    free(table);
}


/* ============================================================
 * PID Allocation
 * ============================================================ */

/*
 * Allocate the next available PID.
 *
 * Caller must hold table->lock.
 */
static int allocate_pid_locked(ProcessTable *table)
{
    int starting_pid;
    int candidate;

    if (table == NULL)
    {
        return -1;
    }

    starting_pid = table->next_pid;

    /*
     * Search for an unused PID.
     *
     * The process table is small, so a linear search is entirely
     * appropriate for this simulator.
     */
    do
    {
        candidate = table->next_pid;

        /*
         * Prevent integer overflow.
         */
        if (table->next_pid >= 9999)
        {
            table->next_pid = FIRST_PID;
        }
        else
        {
            table->next_pid++;
        }

        if (find_process_index_locked(table, candidate) < 0)
        {
            return candidate;
        }

    } while (table->next_pid != starting_pid);


    /*
     * No available PID.
     */
    return -1;
}


/* ============================================================
 * Process Creation
 * ============================================================ */

int process_create(ProcessTable *table,
                   const char *name,
                   int priority,
                   int burst_time)
{
    PCB *process;
    int pid;

    if (table == NULL ||
        name == NULL ||
        name[0] == '\0' ||
        burst_time <= 0)
    {
        return -1;
    }


    /*
     * Priority values are kept within a simple simulator range.
     *
     * 1   = highest priority
     * 100 = lowest priority
     */
    if (priority < 1 || priority > 100)
    {
        return -1;
    }


    pthread_mutex_lock(&table->lock);


    /*
     * Process table capacity.
     */
    if (table->count >= MAX_PROCESSES)
    {
        pthread_mutex_unlock(&table->lock);

        logger_log(
            LOG_WARN,
            "Process creation failed: process table is full."
        );

        return -1;
    }


    /*
     * Allocate a PID.
     */
    pid = allocate_pid_locked(table);

    if (pid < 0)
    {
        pthread_mutex_unlock(&table->lock);

        logger_log(
            LOG_ERROR,
            "Process creation failed: no available PID."
        );

        return -1;
    }


    /*
     * The next free slot becomes the new PCB.
     */
    process = &table->processes[table->count];

    memset(process, 0, sizeof(*process));


    /*
     * Fill PCB fields.
     */
    process->pid = pid;
    process->parent_pid = 0;

    copy_process_name(
        process->name,
        sizeof(process->name),
        name
    );

    process->state = PROCESS_READY;

    process->priority = priority;

    process->burst_time = burst_time;
    process->remaining_time = burst_time;

    process->cpu_time = 0;
    process->context_switches = 0;

    process->created_at = time(NULL);
    process->started_at = 0;
    process->terminated_at = 0;

    process->memory_required = 0;
    process->memory_address = 0;

    process->exit_code = 0;


    /*
     * Update table statistics.
     */
    table->count++;
    table->active_count++;


    pthread_mutex_unlock(&table->lock);


    logger_log(
        LOG_INFO,
        "Process created: PID=%d name='%s' priority=%d burst=%d.",
        pid,
        process->name,
        priority,
        burst_time
    );


    return pid;
}


/* ============================================================
 * Process Termination
 * ============================================================ */

int process_kill(ProcessTable *table,
                 int pid)
{
    int index;
    PCB *process;


    if (table == NULL || pid <= 0)
    {
        return -1;
    }


    pthread_mutex_lock(&table->lock);


    index = find_process_index_locked(table, pid);

    if (index < 0)
    {
        pthread_mutex_unlock(&table->lock);

        return -1;
    }


    process = &table->processes[index];


    /*
     * A terminated process cannot be killed again.
     */
    if (process->state == PROCESS_TERMINATED)
    {
        pthread_mutex_unlock(&table->lock);

        return -1;
    }


    process->state = PROCESS_TERMINATED;
    process->terminated_at = time(NULL);
    process->exit_code = 0;


    if (table->active_count > 0)
    {
        table->active_count--;
    }


    pthread_mutex_unlock(&table->lock);


    logger_log(
        LOG_INFO,
        "Process terminated: PID=%d name='%s'.",
        pid,
        process->name
    );


    return 0;
}


/* ============================================================
 * Suspend
 * ============================================================ */

int process_suspend(ProcessTable *table,
                    int pid)
{
    int index;
    PCB *process;


    if (table == NULL || pid <= 0)
    {
        return -1;
    }


    pthread_mutex_lock(&table->lock);


    index = find_process_index_locked(table, pid);

    if (index < 0)
    {
        pthread_mutex_unlock(&table->lock);

        return -1;
    }


    process = &table->processes[index];


    /*
     * Only active processes can be suspended.
     */
    if (process->state != PROCESS_READY &&
        process->state != PROCESS_RUNNING)
    {
        pthread_mutex_unlock(&table->lock);

        return -1;
    }


    process->state = PROCESS_SUSPENDED;


    pthread_mutex_unlock(&table->lock);


    logger_log(
        LOG_INFO,
        "Process suspended: PID=%d.",
        pid
    );


    return 0;
}


/* ============================================================
 * Resume
 * ============================================================ */

int process_resume(ProcessTable *table,
                   int pid)
{
    int index;
    PCB *process;


    if (table == NULL || pid <= 0)
    {
        return -1;
    }


    pthread_mutex_lock(&table->lock);


    index = find_process_index_locked(table, pid);

    if (index < 0)
    {
        pthread_mutex_unlock(&table->lock);

        return -1;
    }


    process = &table->processes[index];


    if (process->state != PROCESS_SUSPENDED)
    {
        pthread_mutex_unlock(&table->lock);

        return -1;
    }


    process->state = PROCESS_READY;


    pthread_mutex_unlock(&table->lock);


    logger_log(
        LOG_INFO,
        "Process resumed: PID=%d.",
        pid
    );


    return 0;
}


/* ============================================================
 * Set Process State
 * ============================================================ */

int process_set_state(ProcessTable *table,
                      int pid,
                      ProcessState state)
{
    int index;
    PCB *process;
    ProcessState old_state;


    if (table == NULL || pid <= 0)
    {
        return -1;
    }


    if (state < PROCESS_NEW ||
        state > PROCESS_TERMINATED)
    {
        return -1;
    }


    pthread_mutex_lock(&table->lock);


    index = find_process_index_locked(table, pid);

    if (index < 0)
    {
        pthread_mutex_unlock(&table->lock);

        return -1;
    }


    process = &table->processes[index];

    old_state = process->state;


    /*
     * Do not modify an already terminated process.
     */
    if (old_state == PROCESS_TERMINATED &&
        state != PROCESS_TERMINATED)
    {
        pthread_mutex_unlock(&table->lock);

        return -1;
    }


    /*
     * Maintain active process count.
     */
    if (is_active_state(old_state) &&
        !is_active_state(state))
    {
        if (table->active_count > 0)
        {
            table->active_count--;
        }

        process->terminated_at = time(NULL);
    }


    if (!is_active_state(old_state) &&
        is_active_state(state))
    {
        table->active_count++;
    }


    process->state = state;


    /*
     * First transition to RUNNING records the start time.
     */
    if (state == PROCESS_RUNNING &&
        process->started_at == 0)
    {
        process->started_at = time(NULL);
    }


    pthread_mutex_unlock(&table->lock);


    logger_log(
        LOG_INFO,
        "PID=%d state changed: %s -> %s.",
        pid,
        process_state_string(old_state),
        process_state_string(state)
    );


    return 0;
}


/* ============================================================
 * Process Lookup
 * ============================================================ */

int process_get(ProcessTable *table,
                int pid,
                PCB *out)
{
    int index;


    if (table == NULL ||
        out == NULL ||
        pid <= 0)
    {
        return -1;
    }


    pthread_mutex_lock(&table->lock);


    index = find_process_index_locked(table, pid);

    if (index < 0)
    {
        pthread_mutex_unlock(&table->lock);

        return -1;
    }


    /*
     * Copy the PCB while the lock is held.
     */
    *out = table->processes[index];


    pthread_mutex_unlock(&table->lock);


    return 0;
}


/* ============================================================
 * Find By Name
 * ============================================================ */

int process_find_by_name(ProcessTable *table,
                         const char *name)
{
    int pid = -1;


    if (table == NULL ||
        name == NULL ||
        name[0] == '\0')
    {
        return -1;
    }


    pthread_mutex_lock(&table->lock);


    for (size_t i = 0; i < table->count; ++i)
    {
        PCB *process = &table->processes[i];

        if (strcmp(process->name, name) == 0 &&
            process->state != PROCESS_TERMINATED)
        {
            pid = process->pid;
            break;
        }
    }


    pthread_mutex_unlock(&table->lock);


    return pid;
}


/* ============================================================
 * Process Listing
 * ============================================================ */

void process_list(ProcessTable *table)
{
    if (table == NULL)
    {
        printf("Process table is unavailable.\n");
        return;
    }


    pthread_mutex_lock(&table->lock);


    printf("\n");
    printf("==========================================================================\n");
    printf("                         PROCESS TABLE\n");
    printf("==========================================================================\n");

    printf(
        "%-6s %-20s %-12s %-10s %-10s %-10s\n",
        "PID",
        "NAME",
        "STATE",
        "PRIORITY",
        "BURST",
        "REMAINING"
    );

    printf(
        "--------------------------------------------------------------------------\n"
    );


    if (table->count == 0)
    {
        printf("No processes currently exist.\n");
    }
    else
    {
        for (size_t i = 0; i < table->count; ++i)
        {
            PCB *process = &table->processes[i];

            printf(
                "%-6d %-20s %-12s %-10d %-10d %-10d\n",
                process->pid,
                process->name,
                process_state_string(process->state),
                process->priority,
                process->burst_time,
                process->remaining_time
            );
        }
    }


    printf("--------------------------------------------------------------------------\n");

    printf(
        "Total records: %zu    Active: %zu\n",
        table->count,
        table->active_count
    );

    printf(
        "==========================================================================\n"
    );


    pthread_mutex_unlock(&table->lock);
}


/* ============================================================
 * Process Counts
 * ============================================================ */

size_t process_active_count(ProcessTable *table)
{
    size_t count;


    if (table == NULL)
    {
        return 0;
    }


    pthread_mutex_lock(&table->lock);

    count = table->active_count;

    pthread_mutex_unlock(&table->lock);


    return count;
}


size_t process_total_count(ProcessTable *table)
{
    size_t count;


    if (table == NULL)
    {
        return 0;
    }


    pthread_mutex_lock(&table->lock);

    count = table->count;

    pthread_mutex_unlock(&table->lock);


    return count;
}


/* ============================================================
 * Process State String
 * ============================================================ */

const char *process_state_string(ProcessState state)
{
    switch (state)
    {
        case PROCESS_NEW:
            return "NEW";

        case PROCESS_READY:
            return "READY";

        case PROCESS_RUNNING:
            return "RUNNING";

        case PROCESS_WAITING:
            return "WAITING";

        case PROCESS_BLOCKED:
            return "BLOCKED";

        case PROCESS_SUSPENDED:
            return "SUSPENDED";

        case PROCESS_TERMINATED:
            return "TERMINATED";

        default:
            return "UNKNOWN";
    }
}


/* ============================================================
 * Active Check
 * ============================================================ */

int process_is_active(ProcessTable *table,
                      int pid)
{
    int index;
    int active = 0;


    if (table == NULL || pid <= 0)
    {
        return 0;
    }


    pthread_mutex_lock(&table->lock);


    index = find_process_index_locked(table, pid);

    if (index >= 0)
    {
        active =
            table->processes[index].state != PROCESS_TERMINATED;
    }


    pthread_mutex_unlock(&table->lock);


    return active;
}


/* ============================================================
 * CPU Time
 * ============================================================ */

int process_add_cpu_time(ProcessTable *table,
                         int pid,
                         unsigned long milliseconds)
{
    int index;


    if (table == NULL || pid <= 0)
    {
        return -1;
    }


    pthread_mutex_lock(&table->lock);


    index = find_process_index_locked(table, pid);

    if (index < 0)
    {
        pthread_mutex_unlock(&table->lock);

        return -1;
    }


    table->processes[index].cpu_time += milliseconds;


    pthread_mutex_unlock(&table->lock);


    return 0;
}


/* ============================================================
 * Context Switches
 * ============================================================ */

int process_increment_context_switches(ProcessTable *table,
                                       int pid)
{
    int index;


    if (table == NULL || pid <= 0)
    {
        return -1;
    }


    pthread_mutex_lock(&table->lock);


    index = find_process_index_locked(table, pid);

    if (index < 0)
    {
        pthread_mutex_unlock(&table->lock);

        return -1;
    }


    table->processes[index].context_switches++;


    pthread_mutex_unlock(&table->lock);


    return 0;
}


/* ============================================================
 * Consume CPU Burst
 * ============================================================ */

int process_consume_burst(ProcessTable *table,
                          int pid,
                          int milliseconds)
{
    int index;


    if (table == NULL ||
        pid <= 0 ||
        milliseconds <= 0)
    {
        return -1;
    }


    pthread_mutex_lock(&table->lock);


    index = find_process_index_locked(table, pid);

    if (index < 0)
    {
        pthread_mutex_unlock(&table->lock);

        return -1;
    }


    /*
     * Never allow remaining time to become negative.
     */
    if (milliseconds >= table->processes[index].remaining_time)
    {
        table->processes[index].remaining_time = 0;
    }
    else
    {
        table->processes[index].remaining_time -= milliseconds;
    }


    table->processes[index].cpu_time +=
        (unsigned long)milliseconds;


    pthread_mutex_unlock(&table->lock);


    return 0;
}


/* ============================================================
 * Running Process Count
 * ============================================================ */

size_t process_running_count(ProcessTable *table)
{
    size_t count = 0;


    if (table == NULL)
    {
        return 0;
    }


    pthread_mutex_lock(&table->lock);


    for (size_t i = 0; i < table->count; ++i)
    {
        if (table->processes[i].state == PROCESS_RUNNING)
        {
            count++;
        }
    }


    pthread_mutex_unlock(&table->lock);


    return count;
}