/*
 * ============================================================
 * File    : scheduler.h
 * Project : Spike OS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * CPU scheduling subsystem.
 *
 * Supported algorithms:
 *
 *   1. FCFS      - First Come First Serve
 *   2. RR        - Round Robin
 *   3. PRIORITY  - Priority Scheduling
 *
 * The scheduler operates on the ProcessTable provided by
 * process.c.
 * ============================================================
 */

#ifndef SPIKE_SCHEDULER_H
#define SPIKE_SCHEDULER_H

#include <pthread.h>
#include <stdatomic.h>

#include "process.h"


/* ============================================================
 * Scheduling Algorithms
 * ============================================================ */

typedef enum
{
    SCHEDULER_FCFS = 0,
    SCHEDULER_ROUND_ROBIN,
    SCHEDULER_PRIORITY

} SchedulerAlgorithm;


/* ============================================================
 * Scheduler
 * ============================================================ */

typedef struct Scheduler
{
    /*
     * Process table controlled by this scheduler.
     *
     * The scheduler does not own the ProcessTable. The kernel
     * owns it.
     */
    ProcessTable *process_table;

    /*
     * Currently selected scheduling algorithm.
     */
    SchedulerAlgorithm algorithm;

    /*
     * Round Robin time quantum.
     *
     * The value represents scheduler ticks.
     */
    int time_quantum;

    /*
     * Number of ticks executed by the scheduler.
     */
    unsigned long total_ticks;

    /*
     * Total number of context switches performed.
     */
    unsigned long context_switches;

    /*
     * PID currently being executed.
     *
     * -1 means no process is currently running.
     */
    int current_pid;

    /*
     * Scheduler thread.
     */
    pthread_t thread;

    /*
     * Protects scheduler-specific state.
     */
    pthread_mutex_t lock;

    /*
     * Indicates whether the scheduler thread is active.
     */
    atomic_int running;

    /*
     * Indicates whether pthread_create() successfully created
     * the scheduler thread.
     */
    atomic_int thread_started;

} Scheduler;


/* ============================================================
 * Initialization / Shutdown
 * ============================================================ */

/*
 * Create and initialize a scheduler.
 *
 * The ProcessTable is borrowed; the scheduler does not own it.
 *
 * Returns:
 *
 *     Scheduler* on success
 *     NULL on failure
 */
Scheduler *scheduler_init(ProcessTable *process_table);


/*
 * Stop the scheduler thread and release scheduler resources.
 *
 * Passing NULL is safe.
 */
void scheduler_shutdown(Scheduler *scheduler);


/* ============================================================
 * Scheduler Lifecycle
 * ============================================================ */

/*
 * Start the scheduler background thread.
 *
 * Returns:
 *
 *      0 on success
 *     -1 on failure
 */
int scheduler_start(Scheduler *scheduler);


/*
 * Request the scheduler thread to stop.
 *
 * This function does not destroy the Scheduler object.
 *
 * Returns:
 *
 *      0 on success
 *     -1 if scheduler is NULL
 */
int scheduler_stop(Scheduler *scheduler);


/* ============================================================
 * Algorithm Selection
 * ============================================================ */

/*
 * Change the scheduling algorithm.
 *
 * Returns:
 *
 *      0 on success
 *     -1 on invalid arguments
 */
int scheduler_set_algorithm(
    Scheduler *scheduler,
    SchedulerAlgorithm algorithm
);


/*
 * Get the currently selected algorithm.
 */
SchedulerAlgorithm scheduler_get_algorithm(
    Scheduler *scheduler
);


/*
 * Convert algorithm enum to readable text.
 */
const char *scheduler_algorithm_string(
    SchedulerAlgorithm algorithm
);


/* ============================================================
 * Round Robin Configuration
 * ============================================================ */

/*
 * Set the Round Robin time quantum.
 *
 * quantum must be greater than zero.
 *
 * Returns:
 *
 *      0 on success
 *     -1 on invalid arguments
 */
int scheduler_set_quantum(
    Scheduler *scheduler,
    int quantum
);


/*
 * Get the current Round Robin quantum.
 */
int scheduler_get_quantum(
    Scheduler *scheduler
);


/* ============================================================
 * Scheduling
 * ============================================================ */

/*
 * Execute one scheduling cycle manually.
 *
 * Useful for:
 *
 *     scheduler status
 *     debugging
 *     tests
 *
 * Returns:
 *
 *      1  if a process was executed
 *      0  if no READY process exists
 *     -1  on error
 */
int scheduler_run_once(Scheduler *scheduler);


/*
 * Get the PID of the currently running process.
 *
 * Returns:
 *
 *     PID >= 1 if a process is running
 *     -1 otherwise
 */
int scheduler_current_pid(Scheduler *scheduler);


/*
 * Get the total number of scheduler ticks.
 */
unsigned long scheduler_total_ticks(
    Scheduler *scheduler
);


/*
 * Get the number of context switches.
 */
unsigned long scheduler_context_switches(
    Scheduler *scheduler
);


/* ============================================================
 * Status
 * ============================================================ */

/*
 * Print scheduler status to the terminal.
 */
void scheduler_print_status(Scheduler *scheduler);

#endif /* SPIKE_SCHEDULER_H */