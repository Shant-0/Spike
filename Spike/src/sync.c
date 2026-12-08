/*
 * ============================================================
 * File    : sync.c
 * Project : myOS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Implementation of the myOS synchronization subsystem.
 *
 * Simulated semaphores and mutexes are implemented with:
 *
 *     pthread_mutex_t
 *     pthread_cond_t
 *
 * No sem_t is used.
 * ============================================================
 */

#include "sync.h"

#include "logger.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/* ============================================================
 * Internal Helpers
 * ============================================================ */

static int find_semaphore_index_locked(
    SyncManager *manager,
    int id)
{
    if (manager == NULL)
    {
        return -1;
    }

    for (size_t i = 0;
         i < MAX_SEMAPHORES;
         ++i)
    {
        if (manager->semaphores[i].used &&
            manager->semaphores[i].id == id)
        {
            return (int)i;
        }
    }

    return -1;
}


static int find_mutex_index_locked(
    SyncManager *manager,
    int id)
{
    if (manager == NULL)
    {
        return -1;
    }

    for (size_t i = 0;
         i < MAX_MUTEXES;
         ++i)
    {
        if (manager->mutexes[i].used &&
            manager->mutexes[i].id == id)
        {
            return (int)i;
        }
    }

    return -1;
}


static int find_free_semaphore_slot(
    SyncManager *manager)
{
    for (size_t i = 0;
         i < MAX_SEMAPHORES;
         ++i)
    {
        if (!manager->semaphores[i].used)
        {
            return (int)i;
        }
    }

    return -1;
}


static int find_free_mutex_slot(
    SyncManager *manager)
{
    for (size_t i = 0;
         i < MAX_MUTEXES;
         ++i)
    {
        if (!manager->mutexes[i].used)
        {
            return (int)i;
        }
    }

    return -1;
}


/* ============================================================
 * Initialization
 * ============================================================ */

SyncManager *sync_init(void)
{
    SyncManager *manager;

    manager =
        calloc(
            1,
            sizeof(*manager)
        );

    if (manager == NULL)
    {
        return NULL;
    }

    if (pthread_mutex_init(
            &manager->manager_lock,
            NULL) != 0)
    {
        free(manager);

        return NULL;
    }

    manager->initialized = 1;

    manager->semaphore_count = 0;
    manager->mutex_count = 0;

    log_info(
        "Synchronization manager initialized."
    );

    return manager;
}


/* ============================================================
 * Shutdown
 * ============================================================ */

void sync_shutdown(
    SyncManager *manager)
{
    if (manager == NULL)
    {
        return;
    }

    /*
     * Destroy synchronization objects that were created.
     */
    for (size_t i = 0;
         i < MAX_SEMAPHORES;
         ++i)
    {
        if (manager->semaphores[i].used)
        {
            pthread_cond_destroy(
                &manager->semaphores[i].condition
            );

            pthread_mutex_destroy(
                &manager->semaphores[i].lock
            );
        }
    }

    for (size_t i = 0;
         i < MAX_MUTEXES;
         ++i)
    {
        if (manager->mutexes[i].used)
        {
            pthread_cond_destroy(
                &manager->mutexes[i].condition
            );

            pthread_mutex_destroy(
                &manager->mutexes[i].lock
            );
        }
    }

    pthread_mutex_destroy(
        &manager->manager_lock
    );

    free(manager);
}


/* ============================================================
 * Semaphore Creation
 * ============================================================ */

SyncResult sync_semaphore_create(
    SyncManager *manager,
    int id,
    const char *name,
    int initial_value)
{
    int index;

    if (manager == NULL ||
        name == NULL ||
        name[0] == '\0' ||
        id < 0 ||
        initial_value < 0)
    {
        return SYNC_INVALID_ARGUMENT;
    }

    if (strlen(name) >= SYNC_NAME_LENGTH)
    {
        return SYNC_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    if (find_semaphore_index_locked(
            manager,
            id) >= 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_ALREADY_EXISTS;
    }

    index =
        find_free_semaphore_slot(
            manager
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_TABLE_FULL;
    }

    SimSemaphore *semaphore =
        &manager->semaphores[index];

    memset(
        semaphore,
        0,
        sizeof(*semaphore)
    );

    semaphore->used = 1;

    semaphore->id = id;

    snprintf(
        semaphore->name,
        sizeof(semaphore->name),
        "%s",
        name
    );

    semaphore->value =
        initial_value;

    semaphore->initial_value =
        initial_value;

    semaphore->waiting_count =
        0;

    /*
     * Each semaphore has its own mutex and condition variable.
     */
    if (pthread_mutex_init(
            &semaphore->lock,
            NULL) != 0)
    {
        memset(
            semaphore,
            0,
            sizeof(*semaphore)
        );

        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_ERROR;
    }

    if (pthread_cond_init(
            &semaphore->condition,
            NULL) != 0)
    {
        pthread_mutex_destroy(
            &semaphore->lock
        );

        memset(
            semaphore,
            0,
            sizeof(*semaphore)
        );

        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_ERROR;
    }

    manager->semaphore_count++;

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    log_info(
        "Semaphore created."
    );

    return SYNC_OK;
}


/* ============================================================
 * Semaphore Destruction
 * ============================================================ */

SyncResult sync_semaphore_destroy(
    SyncManager *manager,
    int id)
{
    int index;

    if (manager == NULL)
    {
        return SYNC_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    index =
        find_semaphore_index_locked(
            manager,
            id
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_NOT_FOUND;
    }

    SimSemaphore *semaphore =
        &manager->semaphores[index];

    /*
     * Lock the semaphore before inspecting its state.
     */
    pthread_mutex_lock(
        &semaphore->lock
    );

    if (semaphore->waiting_count > 0)
    {
        pthread_mutex_unlock(
            &semaphore->lock
        );

        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_BUSY;
    }

    pthread_mutex_unlock(
        &semaphore->lock
    );

    pthread_cond_destroy(
        &semaphore->condition
    );

    pthread_mutex_destroy(
        &semaphore->lock
    );

    memset(
        semaphore,
        0,
        sizeof(*semaphore)
    );

    if (manager->semaphore_count > 0)
    {
        manager->semaphore_count--;
    }

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    return SYNC_OK;
}


/* ============================================================
 * Semaphore Wait
 * ============================================================ */

SyncResult sync_semaphore_wait(
    SyncManager *manager,
    int id)
{
    int index;

    if (manager == NULL)
    {
        return SYNC_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    index =
        find_semaphore_index_locked(
            manager,
            id
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_NOT_FOUND;
    }

    SimSemaphore *semaphore =
        &manager->semaphores[index];

    /*
     * Once the semaphore pointer has been obtained, the
     * manager lock is no longer required.
     */
    pthread_mutex_unlock(
        &manager->manager_lock
    );

    pthread_mutex_lock(
        &semaphore->lock
    );

    /*
     * IMPORTANT:
     *
     * Use while rather than if.
     *
     * pthread_cond_wait() can wake spuriously.
     *
     * Therefore the condition must always be checked again.
     */
    while (semaphore->value == 0)
    {
        semaphore->waiting_count++;

        int wait_result =
            pthread_cond_wait(
                &semaphore->condition,
                &semaphore->lock
            );

        semaphore->waiting_count--;

        if (wait_result != 0)
        {
            pthread_mutex_unlock(
                &semaphore->lock
            );

            return SYNC_ERROR;
        }
    }

    semaphore->value--;

    pthread_mutex_unlock(
        &semaphore->lock
    );

    return SYNC_OK;
}


/* ============================================================
 * Semaphore Try-Wait
 * ============================================================ */

SyncResult sync_semaphore_try_wait(
    SyncManager *manager,
    int id)
{
    int index;

    if (manager == NULL)
    {
        return SYNC_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    index =
        find_semaphore_index_locked(
            manager,
            id
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_NOT_FOUND;
    }

    SimSemaphore *semaphore =
        &manager->semaphores[index];

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    pthread_mutex_lock(
        &semaphore->lock
    );

    if (semaphore->value == 0)
    {
        pthread_mutex_unlock(
            &semaphore->lock
        );

        return SYNC_BUSY;
    }

    semaphore->value--;

    pthread_mutex_unlock(
        &semaphore->lock
    );

    return SYNC_OK;
}


/* ============================================================
 * Semaphore Signal
 * ============================================================ */

SyncResult sync_semaphore_signal(
    SyncManager *manager,
    int id)
{
    int index;

    if (manager == NULL)
    {
        return SYNC_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    index =
        find_semaphore_index_locked(
            manager,
            id
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_NOT_FOUND;
    }

    SimSemaphore *semaphore =
        &manager->semaphores[index];

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    pthread_mutex_lock(
        &semaphore->lock
    );

    /*
     * A counting semaphore has no hard upper limit in the
     * basic implementation.
     */
    semaphore->value++;

    /*
     * Wake one waiting caller.
     *
     * pthread_cond_signal() is sufficient because one signal
     * releases one resource unit.
     */
    if (semaphore->waiting_count > 0)
    {
        pthread_cond_signal(
            &semaphore->condition
        );
    }

    pthread_mutex_unlock(
        &semaphore->lock
    );

    return SYNC_OK;
}


/* ============================================================
 * Semaphore Value
 * ============================================================ */

int sync_semaphore_get_value(
    SyncManager *manager,
    int id)
{
    int index;
    int value;

    if (manager == NULL)
    {
        return -1;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    index =
        find_semaphore_index_locked(
            manager,
            id
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return -1;
    }

    SimSemaphore *semaphore =
        &manager->semaphores[index];

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    pthread_mutex_lock(
        &semaphore->lock
    );

    value =
        semaphore->value;

    pthread_mutex_unlock(
        &semaphore->lock
    );

    return value;
}


/* ============================================================
 * Semaphore Waiters
 * ============================================================ */

int sync_semaphore_get_waiters(
    SyncManager *manager,
    int id)
{
    int index;
    int waiters;

    if (manager == NULL)
    {
        return -1;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    index =
        find_semaphore_index_locked(
            manager,
            id
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return -1;
    }

    SimSemaphore *semaphore =
        &manager->semaphores[index];

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    pthread_mutex_lock(
        &semaphore->lock
    );

    waiters =
        semaphore->waiting_count;

    pthread_mutex_unlock(
        &semaphore->lock
    );

    return waiters;
}


/* ============================================================
 * Mutex Creation
 * ============================================================ */

SyncResult sync_mutex_create(
    SyncManager *manager,
    int id,
    const char *name)
{
    int index;

    if (manager == NULL ||
        name == NULL ||
        name[0] == '\0' ||
        id < 0)
    {
        return SYNC_INVALID_ARGUMENT;
    }

    if (strlen(name) >= SYNC_NAME_LENGTH)
    {
        return SYNC_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    if (find_mutex_index_locked(
            manager,
            id) >= 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_ALREADY_EXISTS;
    }

    index =
        find_free_mutex_slot(
            manager
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_TABLE_FULL;
    }

    SimMutex *mutex =
        &manager->mutexes[index];

    memset(
        mutex,
        0,
        sizeof(*mutex)
    );

    mutex->used = 1;

    mutex->id = id;

    mutex->locked = 0;

    mutex->owner_pid = -1;

    mutex->waiting_count = 0;

    snprintf(
        mutex->name,
        sizeof(mutex->name),
        "%s",
        name
    );

    if (pthread_mutex_init(
            &mutex->lock,
            NULL) != 0)
    {
        memset(
            mutex,
            0,
            sizeof(*mutex)
        );

        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_ERROR;
    }

    if (pthread_cond_init(
            &mutex->condition,
            NULL) != 0)
    {
        pthread_mutex_destroy(
            &mutex->lock
        );

        memset(
            mutex,
            0,
            sizeof(*mutex)
        );

        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_ERROR;
    }

    manager->mutex_count++;

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    log_info(
        "Mutex created."
    );

    return SYNC_OK;
}


/* ============================================================
 * Mutex Destruction
 * ============================================================ */

SyncResult sync_mutex_destroy(
    SyncManager *manager,
    int id)
{
    int index;

    if (manager == NULL)
    {
        return SYNC_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    index =
        find_mutex_index_locked(
            manager,
            id
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_NOT_FOUND;
    }

    SimMutex *mutex =
        &manager->mutexes[index];

    pthread_mutex_lock(
        &mutex->lock
    );

    if (mutex->locked ||
        mutex->waiting_count > 0)
    {
        pthread_mutex_unlock(
            &mutex->lock
        );

        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_BUSY;
    }

    pthread_mutex_unlock(
        &mutex->lock
    );

    pthread_cond_destroy(
        &mutex->condition
    );

    pthread_mutex_destroy(
        &mutex->lock
    );

    memset(
        mutex,
        0,
        sizeof(*mutex)
    );

    if (manager->mutex_count > 0)
    {
        manager->mutex_count--;
    }

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    return SYNC_OK;
}


/* ============================================================
 * Mutex Lock
 * ============================================================ */

SyncResult sync_mutex_lock(
    SyncManager *manager,
    int id,
    int owner_pid)
{
    int index;

    if (manager == NULL ||
        owner_pid <= 0)
    {
        return SYNC_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    index =
        find_mutex_index_locked(
            manager,
            id
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_NOT_FOUND;
    }

    SimMutex *mutex =
        &manager->mutexes[index];

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    pthread_mutex_lock(
        &mutex->lock
    );

    /*
     * A process cannot lock the same non-recursive mutex twice.
     */
    if (mutex->locked &&
        mutex->owner_pid == owner_pid)
    {
        pthread_mutex_unlock(
            &mutex->lock
        );

        return SYNC_BUSY;
    }

    /*
     * Wait until the mutex becomes available.
     */
    while (mutex->locked)
    {
        mutex->waiting_count++;

        int wait_result =
            pthread_cond_wait(
                &mutex->condition,
                &mutex->lock
            );

        mutex->waiting_count--;

        if (wait_result != 0)
        {
            pthread_mutex_unlock(
                &mutex->lock
            );

            return SYNC_ERROR;
        }
    }

    mutex->locked = 1;

    mutex->owner_pid =
        owner_pid;

    pthread_mutex_unlock(
        &mutex->lock
    );

    return SYNC_OK;
}


/* ============================================================
 * Mutex Try-Lock
 * ============================================================ */

SyncResult sync_mutex_try_lock(
    SyncManager *manager,
    int id,
    int owner_pid)
{
    int index;

    if (manager == NULL ||
        owner_pid <= 0)
    {
        return SYNC_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    index =
        find_mutex_index_locked(
            manager,
            id
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_NOT_FOUND;
    }

    SimMutex *mutex =
        &manager->mutexes[index];

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    pthread_mutex_lock(
        &mutex->lock
    );

    if (mutex->locked)
    {
        pthread_mutex_unlock(
            &mutex->lock
        );

        return SYNC_BUSY;
    }

    mutex->locked = 1;

    mutex->owner_pid =
        owner_pid;

    pthread_mutex_unlock(
        &mutex->lock
    );

    return SYNC_OK;
}


/* ============================================================
 * Mutex Unlock
 * ============================================================ */

SyncResult sync_mutex_unlock(
    SyncManager *manager,
    int id,
    int owner_pid)
{
    int index;

    if (manager == NULL ||
        owner_pid <= 0)
    {
        return SYNC_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    index =
        find_mutex_index_locked(
            manager,
            id
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return SYNC_NOT_FOUND;
    }

    SimMutex *mutex =
        &manager->mutexes[index];

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    pthread_mutex_lock(
        &mutex->lock
    );

    if (!mutex->locked)
    {
        pthread_mutex_unlock(
            &mutex->lock
        );

        return SYNC_ERROR;
    }

    if (mutex->owner_pid != owner_pid)
    {
        pthread_mutex_unlock(
            &mutex->lock
        );

        return SYNC_NOT_OWNER;
    }

    mutex->locked = 0;

    mutex->owner_pid = -1;

    /*
     * Wake one process waiting for this mutex.
     */
    if (mutex->waiting_count > 0)
    {
        pthread_cond_signal(
            &mutex->condition
        );
    }

    pthread_mutex_unlock(
        &mutex->lock
    );

    return SYNC_OK;
}


/* ============================================================
 * Mutex Is Locked
 * ============================================================ */

int sync_mutex_is_locked(
    SyncManager *manager,
    int id)
{
    int index;
    int locked;

    if (manager == NULL)
    {
        return 0;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    index =
        find_mutex_index_locked(
            manager,
            id
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return 0;
    }

    SimMutex *mutex =
        &manager->mutexes[index];

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    pthread_mutex_lock(
        &mutex->lock
    );

    locked =
        mutex->locked;

    pthread_mutex_unlock(
        &mutex->lock
    );

    return locked;
}


/* ============================================================
 * Mutex Owner
 * ============================================================ */

int sync_mutex_get_owner(
    SyncManager *manager,
    int id)
{
    int index;
    int owner;

    if (manager == NULL)
    {
        return -2;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    index =
        find_mutex_index_locked(
            manager,
            id
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return -2;
    }

    SimMutex *mutex =
        &manager->mutexes[index];

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    pthread_mutex_lock(
        &mutex->lock
    );

    owner =
        mutex->owner_pid;

    pthread_mutex_unlock(
        &mutex->lock
    );

    return owner;
}


/* ============================================================
 * Mutex Waiters
 * ============================================================ */

int sync_mutex_get_waiters(
    SyncManager *manager,
    int id)
{
    int index;
    int waiters;

    if (manager == NULL)
    {
        return -1;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    index =
        find_mutex_index_locked(
            manager,
            id
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->manager_lock
        );

        return -1;
    }

    SimMutex *mutex =
        &manager->mutexes[index];

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    pthread_mutex_lock(
        &mutex->lock
    );

    waiters =
        mutex->waiting_count;

    pthread_mutex_unlock(
        &mutex->lock
    );

    return waiters;
}


/* ============================================================
 * Counts
 * ============================================================ */

size_t sync_get_semaphore_count(
    SyncManager *manager)
{
    size_t count;

    if (manager == NULL)
    {
        return 0;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    count =
        manager->semaphore_count;

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    return count;
}


size_t sync_get_mutex_count(
    SyncManager *manager)
{
    size_t count;

    if (manager == NULL)
    {
        return 0;
    }

    pthread_mutex_lock(
        &manager->manager_lock
    );

    count =
        manager->mutex_count;

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    return count;
}


/* ============================================================
 * Status
 * ============================================================ */

void sync_print_status(
    SyncManager *manager)
{
    if (manager == NULL)
    {
        printf(
            "Synchronization manager unavailable.\n"
        );

        return;
    }

    printf("\n");
    printf(
        "============================================================\n"
    );

    printf(
        "                 SYNCHRONIZATION STATUS\n"
    );

    printf(
        "============================================================\n"
    );


    /* --------------------------------------------------------
     * Semaphores
     * -------------------------------------------------------- */

    printf("\nSEMAPHORES\n");

    printf(
        "------------------------------------------------------------\n"
    );

    printf(
        "%-6s %-20s %-10s %-10s\n",
        "ID",
        "NAME",
        "VALUE",
        "WAITERS"
    );

    printf(
        "------------------------------------------------------------\n"
    );

    pthread_mutex_lock(
        &manager->manager_lock
    );

    for (size_t i = 0;
         i < MAX_SEMAPHORES;
         ++i)
    {
        SimSemaphore *semaphore =
            &manager->semaphores[i];

        if (!semaphore->used)
        {
            continue;
        }

        pthread_mutex_lock(
            &semaphore->lock
        );

        printf(
            "%-6d %-20s %-10d %-10d\n",
            semaphore->id,
            semaphore->name,
            semaphore->value,
            semaphore->waiting_count
        );

        pthread_mutex_unlock(
            &semaphore->lock
        );
    }


    /* --------------------------------------------------------
     * Mutexes
     * -------------------------------------------------------- */

    printf("\nMUTEXES\n");

    printf(
        "------------------------------------------------------------\n"
    );

    printf(
        "%-6s %-20s %-10s %-10s %-10s\n",
        "ID",
        "NAME",
        "STATE",
        "OWNER",
        "WAITERS"
    );

    printf(
        "------------------------------------------------------------\n"
    );

    for (size_t i = 0;
         i < MAX_MUTEXES;
         ++i)
    {
        SimMutex *mutex =
            &manager->mutexes[i];

        if (!mutex->used)
        {
            continue;
        }

        pthread_mutex_lock(
            &mutex->lock
        );

        printf(
            "%-6d %-20s %-10s %-10d %-10d\n",
            mutex->id,
            mutex->name,
            mutex->locked
                ? "LOCKED"
                : "FREE",
            mutex->owner_pid,
            mutex->waiting_count
        );

        pthread_mutex_unlock(
            &mutex->lock
        );
    }

    pthread_mutex_unlock(
        &manager->manager_lock
    );

    printf(
        "============================================================\n"
    );
}


/* ============================================================
 * Result String
 * ============================================================ */

const char *sync_result_string(
    SyncResult result)
{
    switch (result)
    {
        case SYNC_OK:
            return "success";

        case SYNC_ERROR:
            return "synchronization error";

        case SYNC_INVALID_ARGUMENT:
            return "invalid argument";

        case SYNC_NOT_INITIALIZED:
            return "synchronization manager not initialized";

        case SYNC_ALREADY_EXISTS:
            return "synchronization object already exists";

        case SYNC_NOT_FOUND:
            return "synchronization object not found";

        case SYNC_TABLE_FULL:
            return "synchronization table is full";

        case SYNC_BUSY:
            return "synchronization object is busy";

        case SYNC_NOT_OWNER:
            return "caller does not own the mutex";

        case SYNC_INVALID_VALUE:
            return "invalid synchronization value";

        case SYNC_TIMEOUT:
            return "synchronization operation timed out";

        default:
            return "unknown synchronization error";
    }
}