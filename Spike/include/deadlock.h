/*
 * ============================================================
 * File    : deadlock.h
 * Project : myOS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Deadlock detection and basic recovery subsystem.
 *
 * The simulator maintains:
 *
 *     Allocation Matrix
 *     Request Matrix
 *
 * and uses a standard deadlock-detection algorithm.
 *
 * Resources are represented as integer resource types.
 *
 * Example:
 *
 *             R0   R1   R2
 *     PID 1   1    0    1
 *     PID 2   0    1    0
 *
 * Basic recovery is performed by selecting a victim process
 * and releasing all resources allocated to it.
 * ============================================================
 */

#ifndef MYOS_DEADLOCK_H
#define MYOS_DEADLOCK_H

#include <stddef.h>
#include <pthread.h>

#include "config.h"


/* ============================================================
 * Configuration
 * ============================================================ */

/*
 * Maximum number of simulated resource types.
 */
#define MAX_RESOURCES           32


/*
 * Maximum number of processes tracked by the deadlock manager.
 *
 * Uses the project's MAX_PROCESSES value.
 */
#define DEADLOCK_MAX_PROCESSES  MAX_PROCESSES


/* ============================================================
 * Result Codes
 * ============================================================ */

typedef enum
{
    DEADLOCK_OK = 0,

    DEADLOCK_ERROR = -1,
    DEADLOCK_INVALID_ARGUMENT = -2,
    DEADLOCK_PROCESS_NOT_FOUND = -3,
    DEADLOCK_PROCESS_EXISTS = -4,
    DEADLOCK_RESOURCE_NOT_FOUND = -5,
    DEADLOCK_RESOURCE_EXISTS = -6,
    DEADLOCK_NO_SPACE = -7

} DeadlockResult;


/* ============================================================
 * Resource
 * ============================================================ */

typedef struct DeadlockResource
{
    int used;

    int id;

    char name[64];

    /*
     * Total number of instances.
     */
    int total;

    /*
     * Currently available instances.
     */
    int available;

} DeadlockResource;


/* ============================================================
 * Process Resource State
 * ============================================================ */

typedef struct DeadlockProcess
{
    int used;

    int pid;

    /*
     * Allocation matrix row.
     *
     * allocation[r]
     * = number of resource r currently held.
     */
    int allocation[MAX_RESOURCES];

    /*
     * Request matrix row.
     *
     * request[r]
     * = number of resource r currently requested.
     */
    int request[MAX_RESOURCES];

} DeadlockProcess;


/* ============================================================
 * Detection Result
 * ============================================================ */

typedef struct DeadlockReport
{
    int deadlock_detected;

    /*
     * Number of processes participating in deadlock.
     */
    int deadlocked_count;

    /*
     * PIDs participating in deadlock.
     */
    int deadlocked_pids[DEADLOCK_MAX_PROCESSES];

} DeadlockReport;


/* ============================================================
 * Deadlock Manager
 * ============================================================ */

typedef struct DeadlockManager
{
    DeadlockResource resources[MAX_RESOURCES];

    DeadlockProcess processes[DEADLOCK_MAX_PROCESSES];

    size_t resource_count;

    size_t process_count;

    pthread_mutex_t lock;

} DeadlockManager;


/* ============================================================
 * Initialization
 * ============================================================ */

DeadlockManager *deadlock_init(void);

void deadlock_shutdown(
    DeadlockManager *manager
);


/* ============================================================
 * Resource Management
 * ============================================================ */

DeadlockResult deadlock_add_resource(
    DeadlockManager *manager,
    int resource_id,
    const char *name,
    int total_instances
);


DeadlockResult deadlock_remove_resource(
    DeadlockManager *manager,
    int resource_id
);


/* ============================================================
 * Process Management
 * ============================================================ */

DeadlockResult deadlock_register_process(
    DeadlockManager *manager,
    int pid
);


DeadlockResult deadlock_unregister_process(
    DeadlockManager *manager,
    int pid
);


/* ============================================================
 * Resource Allocation
 * ============================================================ */

/*
 * Allocate resource instances to a process.
 */
DeadlockResult deadlock_allocate(
    DeadlockManager *manager,
    int pid,
    int resource_id,
    int amount
);


/*
 * Release resource instances from a process.
 */
DeadlockResult deadlock_release(
    DeadlockManager *manager,
    int pid,
    int resource_id,
    int amount
);


/*
 * Set/update a process's outstanding resource request.
 */
DeadlockResult deadlock_request(
    DeadlockManager *manager,
    int pid,
    int resource_id,
    int amount
);


/*
 * Cancel a pending request.
 */
DeadlockResult deadlock_cancel_request(
    DeadlockManager *manager,
    int pid,
    int resource_id,
    int amount
);


/* ============================================================
 * Detection
 * ============================================================ */

/*
 * Run the deadlock detection algorithm.
 *
 * The supplied report is filled with the result.
 */
DeadlockResult deadlock_detect(
    DeadlockManager *manager,
    DeadlockReport *report
);


/*
 * Returns 1 if a deadlock exists.
 * Returns 0 otherwise.
 */
int deadlock_exists(
    DeadlockManager *manager
);


/* ============================================================
 * Recovery
 * ============================================================ */

/*
 * Select a victim process.
 *
 * The selected PID is returned through victim_pid.
 */
DeadlockResult deadlock_select_victim(
    DeadlockManager *manager,
    const DeadlockReport *report,
    int *victim_pid
);


/*
 * Recover by terminating/releasing resources of a process.
 *
 * The process remains known to the deadlock manager but all
 * its allocations and outstanding requests are cleared.
 */
DeadlockResult deadlock_recover_process(
    DeadlockManager *manager,
    int victim_pid
);


/*
 * Detect and perform one basic recovery operation.
 *
 * Returns:
 *
 *     1 = deadlock detected and recovery performed
 *     0 = no deadlock
 *    -1 = error
 */
int deadlock_detect_and_recover(
    DeadlockManager *manager,
    int *victim_pid
);


/* ============================================================
 * Information
 * ============================================================ */

int deadlock_get_allocation(
    DeadlockManager *manager,
    int pid,
    int resource_id
);


int deadlock_get_request(
    DeadlockManager *manager,
    int pid,
    int resource_id
);


int deadlock_get_available(
    DeadlockManager *manager,
    int resource_id
);


/*
 * Print allocation/request tables.
 */
void deadlock_print_status(
    DeadlockManager *manager
);


/*
 * Print last/current detection report.
 */
void deadlock_print_report(
    const DeadlockReport *report
);


/*
 * Convert result code to readable text.
 */
const char *deadlock_result_string(
    DeadlockResult result
);

#endif /* MYOS_DEADLOCK_H */