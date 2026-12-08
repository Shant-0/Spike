/*
 * ============================================================
 * File    : sync.h
 * Project : myOS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Synchronization subsystem for the OS simulator.
 *
 * Provides:
 *
 *     1. Simulated counting/binary semaphores
 *     2. Simulated mutexes
 *     3. Ownership tracking
 *     4. Blocking/wakeup using pthread condition variables
 *
 * IMPORTANT:
 * ------------------------------------------------------------
 * This module does NOT use POSIX sem_t.
 *
 * Simulated semaphores are implemented using:
 *
 *     pthread_mutex_t
 *     pthread_cond_t
 *
 * The pthread primitives are only used to safely simulate
 * operating-system synchronization behavior.
 * ============================================================
 */

#ifndef MYOS_SYNC_H
#define MYOS_SYNC_H

#include <stddef.h>
#include <pthread.h>

#include "config.h"


/* ============================================================
 * Configuration
 * ============================================================ */

#define SYNC_NAME_LENGTH 64


/* ============================================================
 * Result Codes
 * ============================================================ */

typedef enum
{
    SYNC_OK = 0,

    SYNC_ERROR = -1,
    SYNC_INVALID_ARGUMENT = -2,
    SYNC_NOT_INITIALIZED = -3,
    SYNC_ALREADY_EXISTS = -4,
    SYNC_NOT_FOUND = -5,
    SYNC_TABLE_FULL = -6,
    SYNC_BUSY = -7,
    SYNC_NOT_OWNER = -8,
    SYNC_INVALID_VALUE = -9,
    SYNC_TIMEOUT = -10

} SyncResult;


/* ============================================================
 * Semaphore
 * ============================================================ */

/*
 * A simulated counting semaphore.
 *
 * The "value" represents the number of currently available
 * resource units.
 *
 * Example:
 *
 *     semaphore value = 3
 *
 *     P() -> 2
 *     P() -> 1
 *     P() -> 0
 *
 *     Another P() blocks until a V() occurs.
 */
typedef struct SimSemaphore
{
    int used;

    int id;

    char name[SYNC_NAME_LENGTH];

    int value;

    int initial_value;

    int waiting_count;

    pthread_mutex_t lock;

    pthread_cond_t condition;

} SimSemaphore;


/* ============================================================
 * Simulated Mutex
 * ============================================================ */

/*
 * The simulated mutex tracks ownership using a PID.
 *
 * owner_pid == -1 means unlocked.
 */
typedef struct SimMutex
{
    int used;

    int id;

    char name[SYNC_NAME_LENGTH];

    int locked;

    int owner_pid;

    int waiting_count;

    pthread_mutex_t lock;

    pthread_cond_t condition;

} SimMutex;


/* ============================================================
 * Synchronization Manager
 * ============================================================ */

typedef struct SyncManager
{
    SimSemaphore semaphores[MAX_SEMAPHORES];

    SimMutex mutexes[MAX_MUTEXES];

    size_t semaphore_count;

    size_t mutex_count;

    pthread_mutex_t manager_lock;

    int initialized;

} SyncManager;


/* ============================================================
 * Initialization / Shutdown
 * ============================================================ */

/*
 * Create and initialize the synchronization manager.
 *
 * Returns:
 *
 *     valid pointer = success
 *     NULL          = failure
 */
SyncManager *sync_init(void);


/*
 * Destroy the synchronization manager.
 */
void sync_shutdown(
    SyncManager *manager
);


/* ============================================================
 * Semaphore Management
 * ============================================================ */

/*
 * Create a semaphore.
 *
 * initial_value must be >= 0.
 *
 * Returns:
 *
 *     SYNC_OK
 *     SYNC_INVALID_ARGUMENT
 *     SYNC_ALREADY_EXISTS
 *     SYNC_TABLE_FULL
 */
SyncResult sync_semaphore_create(
    SyncManager *manager,
    int id,
    const char *name,
    int initial_value
);


/*
 * Destroy a semaphore.
 *
 * A semaphore cannot be destroyed while threads are waiting
 * on it.
 */
SyncResult sync_semaphore_destroy(
    SyncManager *manager,
    int id
);


/*
 * Wait / P / acquire operation.
 *
 * If value > 0:
 *
 *     value--
 *
 * If value == 0:
 *
 *     caller blocks.
 *
 * Returns when the resource becomes available.
 */
SyncResult sync_semaphore_wait(
    SyncManager *manager,
    int id
);


/*
 * Try to acquire a semaphore without blocking.
 *
 * Returns:
 *
 *     SYNC_OK
 *     SYNC_BUSY
 */
SyncResult sync_semaphore_try_wait(
    SyncManager *manager,
    int id
);


/*
 * Signal / V / release operation.
 *
 * Increments the semaphore value and wakes a waiter.
 */
SyncResult sync_semaphore_signal(
    SyncManager *manager,
    int id
);


/*
 * Get current semaphore value.
 */
int sync_semaphore_get_value(
    SyncManager *manager,
    int id
);


/*
 * Get number of waiting callers.
 */
int sync_semaphore_get_waiters(
    SyncManager *manager,
    int id
);


/* ============================================================
 * Mutex Management
 * ============================================================ */

/*
 * Create a simulated mutex.
 */
SyncResult sync_mutex_create(
    SyncManager *manager,
    int id,
    const char *name
);


/*
 * Destroy a simulated mutex.
 */
SyncResult sync_mutex_destroy(
    SyncManager *manager,
    int id
);


/*
 * Lock a simulated mutex.
 *
 * owner_pid identifies the simulated process attempting to
 * acquire the mutex.
 *
 * If another process owns the mutex, the caller blocks.
 */
SyncResult sync_mutex_lock(
    SyncManager *manager,
    int id,
    int owner_pid
);


/*
 * Try to lock a mutex without blocking.
 */
SyncResult sync_mutex_try_lock(
    SyncManager *manager,
    int id,
    int owner_pid
);


/*
 * Unlock a mutex.
 *
 * Only the owning PID may unlock it.
 */
SyncResult sync_mutex_unlock(
    SyncManager *manager,
    int id,
    int owner_pid
);


/*
 * Check whether mutex is locked.
 *
 * Returns:
 *
 *     1 = locked
 *     0 = unlocked/error
 */
int sync_mutex_is_locked(
    SyncManager *manager,
    int id
);


/*
 * Get the owner PID.
 *
 * Returns:
 *
 *     PID >= 0 = owner
 *     -1       = unlocked
 *     -2       = error
 */
int sync_mutex_get_owner(
    SyncManager *manager,
    int id
);


/*
 * Get number of waiting callers.
 */
int sync_mutex_get_waiters(
    SyncManager *manager,
    int id
);


/* ============================================================
 * Information
 * ============================================================ */

/*
 * Return number of active semaphores.
 */
size_t sync_get_semaphore_count(
    SyncManager *manager
);


/*
 * Return number of active mutexes.
 */
size_t sync_get_mutex_count(
    SyncManager *manager
);


/*
 * Print synchronization status.
 */
void sync_print_status(
    SyncManager *manager
);


/*
 * Convert SyncResult to readable text.
 */
const char *sync_result_string(
    SyncResult result
);

#endif /* MYOS_SYNC_H */