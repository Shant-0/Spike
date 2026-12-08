/*
 * ============================================================
 * File    : process.h
 * Project : Spike OS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Process Control Block (PCB) and process-table management.
 *
 * This module is responsible for:
 *
 *   - PCB creation
 *   - PID allocation
 *   - Process states
 *   - Process termination
 *   - Process suspension/resumption
 *   - Process lookup
 *   - Process statistics
 *   - Thread-safe access to the process table
 *
 * The scheduler will use the ProcessTable created here.
 * ============================================================
 */

#ifndef SPIKE_PROCESS_H
#define SPIKE_PROCESS_H

#include <stddef.h>
#include <time.h>
#include <pthread.h>

#include "config.h"


/* ============================================================
 * Process State
 * ============================================================ */

typedef enum
{
    PROCESS_NEW = 0,
    PROCESS_READY,
    PROCESS_RUNNING,
    PROCESS_WAITING,
    PROCESS_BLOCKED,
    PROCESS_SUSPENDED,
    PROCESS_TERMINATED

} ProcessState;


/* ============================================================
 * Process Control Block
 * ============================================================ */

typedef struct PCB
{
    /* Process identification */
    int pid;
    int parent_pid;

    /* Process name */
    char name[MAX_FILENAME_LEN];

    /* Current process state */
    ProcessState state;

    /* Scheduling information */
    int priority;
    int burst_time;
    int remaining_time;

    /* Runtime statistics */
    unsigned long cpu_time;
    unsigned long context_switches;

    /* Timing information */
    time_t created_at;
    time_t started_at;
    time_t terminated_at;

    /* Memory information */
    size_t memory_required;
    size_t memory_address;

    /* Process-control information */
    int exit_code;

} PCB;


/* ============================================================
 * Process Table
 * ============================================================ */

typedef struct ProcessTable
{
    PCB processes[MAX_PROCESSES];

    /*
     * Number of entries currently stored in the table.
     *
     * A terminated process remains in the table so that the
     * dashboard and logging system can inspect its statistics.
     */
    size_t count;

    /*
     * Number of currently active processes.
     *
     * Terminated processes are not counted here.
     */
    size_t active_count;

    /*
     * Next PID to allocate.
     */
    int next_pid;

    /*
     * Protects the entire process table.
     *
     * The scheduler, shell, IPC, dashboard, and other modules
     * may access the process table concurrently.
     */
    pthread_mutex_t lock;

} ProcessTable;


/* ============================================================
 * Initialization / Shutdown
 * ============================================================ */

/*
 * Create and initialize a process table.
 *
 * Returns:
 *     ProcessTable* on success
 *     NULL on failure
 */
ProcessTable *process_table_init(void);


/*
 * Shut down and release a process table.
 *
 * Passing NULL is safe.
 */
void process_table_shutdown(ProcessTable *table);


/* ============================================================
 * Process Creation
 * ============================================================ */

/*
 * Create a new process.
 *
 * Parameters:
 *
 *     table       Process table
 *     name        Process name
 *     priority    Scheduling priority
 *     burst_time  Required CPU burst time
 *
 * Returns:
 *
 *     Positive PID on success
 *     -1 on failure
 */
int process_create(ProcessTable *table,
                   const char *name,
                   int priority,
                   int burst_time);


/* ============================================================
 * Process Management
 * ============================================================ */

/*
 * Terminate a process.
 *
 * Returns:
 *      0 on success
 *     -1 on failure
 */
int process_kill(ProcessTable *table,
                 int pid);


/*
 * Suspend a process.
 *
 * READY or RUNNING processes can be suspended.
 *
 * Returns:
 *      0 on success
 *     -1 on failure
 */
int process_suspend(ProcessTable *table,
                    int pid);


/*
 * Resume a suspended process.
 *
 * The process returns to READY state.
 *
 * Returns:
 *      0 on success
 *     -1 on failure
 */
int process_resume(ProcessTable *table,
                   int pid);


/*
 * Change a process state.
 *
 * Intended primarily for the scheduler and synchronization
 * subsystem.
 *
 * Returns:
 *      0 on success
 *     -1 on failure
 */
int process_set_state(ProcessTable *table,
                      int pid,
                      ProcessState state);


/* ============================================================
 * Process Lookup
 * ============================================================ */

/*
 * Copy a process PCB into the caller-provided structure.
 *
 * This is safer than returning an internal PCB pointer because
 * the process table lock is released before the caller uses
 * the copy.
 *
 * Returns:
 *      0 on success
 *     -1 if PID does not exist or arguments are invalid
 */
int process_get(ProcessTable *table,
                int pid,
                PCB *out);


/*
 * Find a process by name.
 *
 * Returns:
 *      PID on success
 *     -1 if not found
 */
int process_find_by_name(ProcessTable *table,
                         const char *name);


/* ============================================================
 * Process Information
 * ============================================================ */

/*
 * Print the complete process table.
 */
void process_list(ProcessTable *table);


/*
 * Return the number of active processes.
 */
size_t process_active_count(ProcessTable *table);


/*
 * Return the total number of process records.
 */
size_t process_total_count(ProcessTable *table);


/*
 * Convert a process state to a readable string.
 */
const char *process_state_string(ProcessState state);


/*
 * Check whether a process is active.
 *
 * Returns:
 *      1 if active
 *      0 if terminated/not found
 */
int process_is_active(ProcessTable *table,
                      int pid);


/* ============================================================
 * Process Runtime Statistics
 * ============================================================ */

/*
 * Add CPU time to a process.
 */
int process_add_cpu_time(ProcessTable *table,
                         int pid,
                         unsigned long milliseconds);


/*
 * Increment the process context-switch counter.
 */
int process_increment_context_switches(ProcessTable *table,
                                       int pid);


/*
 * Consume CPU burst time.
 *
 * remaining_time is reduced by milliseconds, but never below 0.
 */
int process_consume_burst(ProcessTable *table,
                          int pid,
                          int milliseconds);


/*
 * Return the number of currently running processes.
 */
size_t process_running_count(ProcessTable *table);

#endif /* SPIKE_PROCESS_H */