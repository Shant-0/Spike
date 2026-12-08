/*
 * ============================================================
 * File    : deadlock.c
 * Project : myOS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Deadlock detection and basic recovery implementation.
 *
 * Detection algorithm:
 *
 *     1. Work = Available
 *     2. Find a process whose outstanding request can be
 *        satisfied by Work.
 *     3. Pretend that process completes.
 *     4. Add its allocated resources back to Work.
 *     5. Repeat.
 *
 * Processes that cannot be completed are considered
 * deadlocked.
 * ============================================================
 */

#include "deadlock.h"
#include "logger.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/* ============================================================
 * Internal Helpers
 * ============================================================ */

static int find_resource_index_locked(
    DeadlockManager *manager,
    int resource_id)
{
    if (manager == NULL)
    {
        return -1;
    }

    for (size_t i = 0;
         i < MAX_RESOURCES;
         ++i)
    {
        if (manager->resources[i].used &&
            manager->resources[i].id == resource_id)
        {
            return (int)i;
        }
    }

    return -1;
}


static int find_process_index_locked(
    DeadlockManager *manager,
    int pid)
{
    if (manager == NULL)
    {
        return -1;
    }

    for (size_t i = 0;
         i < DEADLOCK_MAX_PROCESSES;
         ++i)
    {
        if (manager->processes[i].used &&
            manager->processes[i].pid == pid)
        {
            return (int)i;
        }
    }

    return -1;
}


static int find_free_resource_slot(
    DeadlockManager *manager)
{
    for (size_t i = 0;
         i < MAX_RESOURCES;
         ++i)
    {
        if (!manager->resources[i].used)
        {
            return (int)i;
        }
    }

    return -1;
}


static int find_free_process_slot(
    DeadlockManager *manager)
{
    for (size_t i = 0;
         i < DEADLOCK_MAX_PROCESSES;
         ++i)
    {
        if (!manager->processes[i].used)
        {
            return (int)i;
        }
    }

    return -1;
}


/* ============================================================
 * Initialization
 * ============================================================ */

DeadlockManager *deadlock_init(void)
{
    DeadlockManager *manager;

    manager =
        calloc(
            1,
            sizeof(*manager)
        );

    if (manager == NULL)
    {
        log_error(
            "Failed to allocate deadlock manager."
        );

        return NULL;
    }

    if (pthread_mutex_init(
            &manager->lock,
            NULL) != 0)
    {
        free(manager);

        return NULL;
    }

    manager->resource_count = 0;
    manager->process_count = 0;

    log_info(
        "Deadlock manager initialized."
    );

    return manager;
}


/* ============================================================
 * Shutdown
 * ============================================================ */

void deadlock_shutdown(
    DeadlockManager *manager)
{
    if (manager == NULL)
    {
        return;
    }

    pthread_mutex_destroy(
        &manager->lock
    );

    log_info(
        "Deadlock manager shutting down."
    );

    free(manager);
}


/* ============================================================
 * Resource Management
 * ============================================================ */

DeadlockResult deadlock_add_resource(
    DeadlockManager *manager,
    int resource_id,
    const char *name,
    int total_instances)
{
    int index;

    if (manager == NULL ||
        name == NULL ||
        name[0] == '\0' ||
        resource_id < 0 ||
        total_instances <= 0)
    {
        return DEADLOCK_INVALID_ARGUMENT;
    }

    if (strlen(name) >= 64)
    {
        return DEADLOCK_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->lock
    );

    if (find_resource_index_locked(
            manager,
            resource_id) >= 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_RESOURCE_EXISTS;
    }

    index =
        find_free_resource_slot(manager);

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_NO_SPACE;
    }

    DeadlockResource *resource =
        &manager->resources[index];

    resource->used = 1;
    resource->id = resource_id;
    resource->total = total_instances;
    resource->available = total_instances;

    snprintf(
        resource->name,
        sizeof(resource->name),
        "%s",
        name
    );

    manager->resource_count++;

    pthread_mutex_unlock(
        &manager->lock
    );

    log_info(
        "Deadlock resource registered."
    );

    return DEADLOCK_OK;
}


/* ============================================================
 * Remove Resource
 * ============================================================ */

DeadlockResult deadlock_remove_resource(
    DeadlockManager *manager,
    int resource_id)
{
    int index;

    if (manager == NULL)
    {
        return DEADLOCK_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->lock
    );

    index =
        find_resource_index_locked(
            manager,
            resource_id
        );

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_RESOURCE_NOT_FOUND;
    }

    /*
     * A resource can only be removed when all instances
     * have been returned.
     */
    if (manager->resources[index].available !=
        manager->resources[index].total)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_ERROR;
    }

    memset(
        &manager->resources[index],
        0,
        sizeof(manager->resources[index])
    );

    if (manager->resource_count > 0)
    {
        manager->resource_count--;
    }

    pthread_mutex_unlock(
        &manager->lock
    );

    return DEADLOCK_OK;
}


/* ============================================================
 * Process Registration
 * ============================================================ */

DeadlockResult deadlock_register_process(
    DeadlockManager *manager,
    int pid)
{
    int index;

    if (manager == NULL ||
        pid <= 0)
    {
        return DEADLOCK_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->lock
    );

    if (find_process_index_locked(
            manager,
            pid) >= 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_PROCESS_EXISTS;
    }

    index =
        find_free_process_slot(manager);

    if (index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_NO_SPACE;
    }

    memset(
        &manager->processes[index],
        0,
        sizeof(manager->processes[index])
    );

    manager->processes[index].used = 1;
    manager->processes[index].pid = pid;

    manager->process_count++;

    pthread_mutex_unlock(
        &manager->lock
    );

    return DEADLOCK_OK;
}


/* ============================================================
 * Process Unregistration
 * ============================================================ */

DeadlockResult deadlock_unregister_process(
    DeadlockManager *manager,
    int pid)
{
    int process_index;

    if (manager == NULL ||
        pid <= 0)
    {
        return DEADLOCK_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->lock
    );

    process_index =
        find_process_index_locked(
            manager,
            pid
        );

    if (process_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_PROCESS_NOT_FOUND;
    }

    DeadlockProcess *process =
        &manager->processes[process_index];

    /*
     * Release every resource held by the process.
     */
    for (size_t r = 0;
         r < MAX_RESOURCES;
         ++r)
    {
        if (process->allocation[r] > 0 &&
            manager->resources[r].used)
        {
            manager->resources[r].available +=
                process->allocation[r];
        }

        process->allocation[r] = 0;
        process->request[r] = 0;
    }

    memset(
        process,
        0,
        sizeof(*process)
    );

    if (manager->process_count > 0)
    {
        manager->process_count--;
    }

    pthread_mutex_unlock(
        &manager->lock
    );

    return DEADLOCK_OK;
}


/* ============================================================
 * Allocate Resource
 * ============================================================ */

DeadlockResult deadlock_allocate(
    DeadlockManager *manager,
    int pid,
    int resource_id,
    int amount)
{
    int process_index;
    int resource_index;

    if (manager == NULL ||
        pid <= 0 ||
        amount <= 0)
    {
        return DEADLOCK_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->lock
    );

    process_index =
        find_process_index_locked(
            manager,
            pid
        );

    if (process_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_PROCESS_NOT_FOUND;
    }

    resource_index =
        find_resource_index_locked(
            manager,
            resource_id
        );

    if (resource_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_RESOURCE_NOT_FOUND;
    }

    DeadlockResource *resource =
        &manager->resources[resource_index];

    DeadlockProcess *process =
        &manager->processes[process_index];

    if (resource->available < amount)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_ERROR;
    }

    resource->available -= amount;

    process->allocation[resource_index] +=
        amount;

    /*
     * If this allocation satisfies a pending request,
     * reduce that request accordingly.
     */
    if (process->request[resource_index] >= amount)
    {
        process->request[resource_index] -=
            amount;
    }
    else
    {
        process->request[resource_index] = 0;
    }

    pthread_mutex_unlock(
        &manager->lock
    );

    return DEADLOCK_OK;
}


/* ============================================================
 * Release Resource
 * ============================================================ */

DeadlockResult deadlock_release(
    DeadlockManager *manager,
    int pid,
    int resource_id,
    int amount)
{
    int process_index;
    int resource_index;

    if (manager == NULL ||
        pid <= 0 ||
        amount <= 0)
    {
        return DEADLOCK_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->lock
    );

    process_index =
        find_process_index_locked(
            manager,
            pid
        );

    if (process_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_PROCESS_NOT_FOUND;
    }

    resource_index =
        find_resource_index_locked(
            manager,
            resource_id
        );

    if (resource_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_RESOURCE_NOT_FOUND;
    }

    DeadlockProcess *process =
        &manager->processes[process_index];

    DeadlockResource *resource =
        &manager->resources[resource_index];

    if (process->allocation[resource_index] <
        amount)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_ERROR;
    }

    process->allocation[resource_index] -=
        amount;

    resource->available += amount;

    pthread_mutex_unlock(
        &manager->lock
    );

    return DEADLOCK_OK;
}


/* ============================================================
 * Resource Request
 * ============================================================ */

DeadlockResult deadlock_request(
    DeadlockManager *manager,
    int pid,
    int resource_id,
    int amount)
{
    int process_index;
    int resource_index;

    if (manager == NULL ||
        pid <= 0 ||
        amount <= 0)
    {
        return DEADLOCK_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->lock
    );

    process_index =
        find_process_index_locked(
            manager,
            pid
        );

    if (process_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_PROCESS_NOT_FOUND;
    }

    resource_index =
        find_resource_index_locked(
            manager,
            resource_id
        );

    if (resource_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_RESOURCE_NOT_FOUND;
    }

    manager->processes[process_index]
        .request[resource_index] += amount;

    pthread_mutex_unlock(
        &manager->lock
    );

    return DEADLOCK_OK;
}


/* ============================================================
 * Cancel Request
 * ============================================================ */

DeadlockResult deadlock_cancel_request(
    DeadlockManager *manager,
    int pid,
    int resource_id,
    int amount)
{
    int process_index;
    int resource_index;

    if (manager == NULL ||
        pid <= 0 ||
        amount <= 0)
    {
        return DEADLOCK_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->lock
    );

    process_index =
        find_process_index_locked(
            manager,
            pid
        );

    if (process_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_PROCESS_NOT_FOUND;
    }

    resource_index =
        find_resource_index_locked(
            manager,
            resource_id
        );

    if (resource_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_RESOURCE_NOT_FOUND;
    }

    int *request =
        &manager->processes[process_index]
             .request[resource_index];

    if (*request < amount)
    {
        *request = 0;
    }
    else
    {
        *request -= amount;
    }

    pthread_mutex_unlock(
        &manager->lock
    );

    return DEADLOCK_OK;
}


/* ============================================================
 * Deadlock Detection
 * ============================================================ */

DeadlockResult deadlock_detect(
    DeadlockManager *manager,
    DeadlockReport *report)
{
    int work[MAX_RESOURCES];
    int finish[DEADLOCK_MAX_PROCESSES];
    int progress;

    if (manager == NULL ||
        report == NULL)
    {
        return DEADLOCK_INVALID_ARGUMENT;
    }

    memset(
        report,
        0,
        sizeof(*report)
    );

    pthread_mutex_lock(
        &manager->lock
    );

    /*
     * Work initially equals currently available resources.
     */
    for (size_t r = 0;
         r < MAX_RESOURCES;
         ++r)
    {
        if (manager->resources[r].used)
        {
            work[r] =
                manager->resources[r].available;
        }
        else
        {
            work[r] = 0;
        }
    }

    /*
     * Initially no process has been simulated as finished.
     */
    for (size_t p = 0;
         p < DEADLOCK_MAX_PROCESSES;
         ++p)
    {
        finish[p] =
            !manager->processes[p].used;
    }

    /*
     * Repeatedly find processes whose requests can be
     * satisfied.
     */
    do
    {
        progress = 0;

        for (size_t p = 0;
             p < DEADLOCK_MAX_PROCESSES;
             ++p)
        {
            if (finish[p])
            {
                continue;
            }

            DeadlockProcess *process =
                &manager->processes[p];

            int can_finish = 1;

            /*
             * Check whether Work >= Request.
             */
            for (size_t r = 0;
                 r < MAX_RESOURCES;
                 ++r)
            {
                if (process->request[r] >
                    work[r])
                {
                    can_finish = 0;
                    break;
                }
            }

            if (!can_finish)
            {
                continue;
            }

            /*
             * Pretend process completes and releases
             * all its allocated resources.
             */
            for (size_t r = 0;
                 r < MAX_RESOURCES;
                 ++r)
            {
                work[r] +=
                    process->allocation[r];
            }

            finish[p] = 1;

            progress = 1;
        }

    } while (progress);


    /*
     * Any unfinished process is part of a deadlock.
     */
    for (size_t p = 0;
         p < DEADLOCK_MAX_PROCESSES;
         ++p)
    {
        if (!manager->processes[p].used ||
            finish[p])
        {
            continue;
        }

        if (report->deadlocked_count <
            DEADLOCK_MAX_PROCESSES)
        {
            report->deadlocked_pids[
                report->deadlocked_count
            ] =
                manager->processes[p].pid;

            report->deadlocked_count++;
        }
    }

    report->deadlock_detected =
        report->deadlocked_count > 0;

    pthread_mutex_unlock(
        &manager->lock
    );

    return DEADLOCK_OK;
}


/* ============================================================
 * Deadlock Exists
 * ============================================================ */

int deadlock_exists(
    DeadlockManager *manager)
{
    DeadlockReport report;

    if (deadlock_detect(
            manager,
            &report) != DEADLOCK_OK)
    {
        return 0;
    }

    return report.deadlock_detected;
}


/* ============================================================
 * Select Victim
 * ============================================================ */

DeadlockResult deadlock_select_victim(
    DeadlockManager *manager,
    const DeadlockReport *report,
    int *victim_pid)
{
    int selected_pid = -1;
    int largest_allocation = -1;

    if (manager == NULL ||
        report == NULL ||
        victim_pid == NULL)
    {
        return DEADLOCK_INVALID_ARGUMENT;
    }

    if (!report->deadlock_detected ||
        report->deadlocked_count <= 0)
    {
        return DEADLOCK_PROCESS_NOT_FOUND;
    }

    pthread_mutex_lock(
        &manager->lock
    );

    /*
     * Basic victim policy:
     *
     * terminate the deadlocked process holding the largest
     * number of resource instances.
     *
     * This tends to release the largest amount of resources.
     */
    for (int i = 0;
         i < report->deadlocked_count;
         ++i)
    {
        int pid =
            report->deadlocked_pids[i];

        int process_index =
            find_process_index_locked(
                manager,
                pid
            );

        if (process_index < 0)
        {
            continue;
        }

        int allocation_count = 0;

        for (size_t r = 0;
             r < MAX_RESOURCES;
             ++r)
        {
            allocation_count +=
                manager->processes[
                    process_index
                ].allocation[r];
        }

        if (allocation_count >
            largest_allocation)
        {
            largest_allocation =
                allocation_count;

            selected_pid =
                pid;
        }
    }

    pthread_mutex_unlock(
        &manager->lock
    );

    if (selected_pid < 0)
    {
        return DEADLOCK_PROCESS_NOT_FOUND;
    }

    *victim_pid =
        selected_pid;

    return DEADLOCK_OK;
}


/* ============================================================
 * Recovery
 * ============================================================ */

DeadlockResult deadlock_recover_process(
    DeadlockManager *manager,
    int victim_pid)
{
    int process_index;

    if (manager == NULL ||
        victim_pid <= 0)
    {
        return DEADLOCK_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(
        &manager->lock
    );

    process_index =
        find_process_index_locked(
            manager,
            victim_pid
        );

    if (process_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return DEADLOCK_PROCESS_NOT_FOUND;
    }

    DeadlockProcess *process =
        &manager->processes[process_index];

    /*
     * Release every resource held by the victim.
     */
    for (size_t r = 0;
         r < MAX_RESOURCES;
         ++r)
    {
        if (manager->resources[r].used)
        {
            manager->resources[r].available +=
                process->allocation[r];
        }

        process->allocation[r] = 0;
        process->request[r] = 0;
    }

    pthread_mutex_unlock(
        &manager->lock
    );

    log_warning(
        "Deadlock recovery released resources from victim process."
    );

    return DEADLOCK_OK;
}


/* ============================================================
 * Detect + Recover
 * ============================================================ */

int deadlock_detect_and_recover(
    DeadlockManager *manager,
    int *victim_pid)
{
    DeadlockReport report;

    if (manager == NULL ||
        victim_pid == NULL)
    {
        return -1;
    }

    if (deadlock_detect(
            manager,
            &report) != DEADLOCK_OK)
    {
        return -1;
    }

    if (!report.deadlock_detected)
    {
        *victim_pid = -1;

        return 0;
    }

    if (deadlock_select_victim(
            manager,
            &report,
            victim_pid) != DEADLOCK_OK)
    {
        return -1;
    }

    if (deadlock_recover_process(
            manager,
            *victim_pid) != DEADLOCK_OK)
    {
        return -1;
    }

    return 1;
}


/* ============================================================
 * Information
 * ============================================================ */

int deadlock_get_allocation(
    DeadlockManager *manager,
    int pid,
    int resource_id)
{
    int process_index;
    int resource_index;
    int value;

    if (manager == NULL)
    {
        return 0;
    }

    pthread_mutex_lock(
        &manager->lock
    );

    process_index =
        find_process_index_locked(
            manager,
            pid
        );

    resource_index =
        find_resource_index_locked(
            manager,
            resource_id
        );

    if (process_index < 0 ||
        resource_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return 0;
    }

    value =
        manager->processes[
            process_index
        ].allocation[
            resource_index
        ];

    pthread_mutex_unlock(
        &manager->lock
    );

    return value;
}


int deadlock_get_request(
    DeadlockManager *manager,
    int pid,
    int resource_id)
{
    int process_index;
    int resource_index;
    int value;

    if (manager == NULL)
    {
        return 0;
    }

    pthread_mutex_lock(
        &manager->lock
    );

    process_index =
        find_process_index_locked(
            manager,
            pid
        );

    resource_index =
        find_resource_index_locked(
            manager,
            resource_id
        );

    if (process_index < 0 ||
        resource_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return 0;
    }

    value =
        manager->processes[
            process_index
        ].request[
            resource_index
        ];

    pthread_mutex_unlock(
        &manager->lock
    );

    return value;
}


int deadlock_get_available(
    DeadlockManager *manager,
    int resource_id)
{
    int resource_index;
    int value;

    if (manager == NULL)
    {
        return 0;
    }

    pthread_mutex_lock(
        &manager->lock
    );

    resource_index =
        find_resource_index_locked(
            manager,
            resource_id
        );

    if (resource_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return 0;
    }

    value =
        manager->resources[
            resource_index
        ].available;

    pthread_mutex_unlock(
        &manager->lock
    );

    return value;
}


/* ============================================================
 * Status
 * ============================================================ */

void deadlock_print_status(
    DeadlockManager *manager)
{
    if (manager == NULL)
    {
        printf(
            "Deadlock manager unavailable.\n"
        );

        return;
    }

    pthread_mutex_lock(
        &manager->lock
    );

    printf("\n");
    printf(
        "============================================================\n"
    );
    printf(
        "                DEADLOCK RESOURCE STATUS\n"
    );
    printf(
        "============================================================\n"
    );

    printf(
        "%-6s %-20s %-10s %-10s\n",
        "ID",
        "RESOURCE",
        "TOTAL",
        "AVAILABLE"
    );

    printf(
        "------------------------------------------------------------\n"
    );

    for (size_t r = 0;
         r < MAX_RESOURCES;
         ++r)
    {
        if (!manager->resources[r].used)
        {
            continue;
        }

        printf(
            "%-6d %-20s %-10d %-10d\n",
            manager->resources[r].id,
            manager->resources[r].name,
            manager->resources[r].total,
            manager->resources[r].available
        );
    }

    printf("\n");

    printf(
        "%-8s %-20s\n",
        "PID",
        "STATUS"
    );

    printf(
        "------------------------------------------------------------\n"
    );

    for (size_t p = 0;
         p < DEADLOCK_MAX_PROCESSES;
         ++p)
    {
        if (!manager->processes[p].used)
        {
            continue;
        }

        printf(
            "%-8d %-20s\n",
            manager->processes[p].pid,
            "REGISTERED"
        );
    }

    printf(
        "============================================================\n"
    );

    pthread_mutex_unlock(
        &manager->lock
    );
}


/* ============================================================
 * Report
 * ============================================================ */

void deadlock_print_report(
    const DeadlockReport *report)
{
    if (report == NULL)
    {
        return;
    }

    printf("\n");
    printf(
        "================ DEADLOCK REPORT ================\n"
    );

    if (!report->deadlock_detected)
    {
        printf(
            "Status: NO DEADLOCK DETECTED\n"
        );
    }
    else
    {
        printf(
            "Status: DEADLOCK DETECTED\n"
        );

        printf(
            "Processes involved: %d\n",
            report->deadlocked_count
        );

        printf(
            "Deadlocked PIDs: "
        );

        for (int i = 0;
             i < report->deadlocked_count;
             ++i)
        {
            printf(
                "%d",
                report->deadlocked_pids[i]
            );

            if (i + 1 <
                report->deadlocked_count)
            {
                printf(", ");
            }
        }

        printf("\n");
    }

    printf(
        "=================================================\n"
    );
}


/* ============================================================
 * Result String
 * ============================================================ */

const char *deadlock_result_string(
    DeadlockResult result)
{
    switch (result)
    {
        case DEADLOCK_OK:
            return "success";

        case DEADLOCK_ERROR:
            return "deadlock subsystem error";

        case DEADLOCK_INVALID_ARGUMENT:
            return "invalid argument";

        case DEADLOCK_PROCESS_NOT_FOUND:
            return "process not found";

        case DEADLOCK_PROCESS_EXISTS:
            return "process already registered";

        case DEADLOCK_RESOURCE_NOT_FOUND:
            return "resource not found";

        case DEADLOCK_RESOURCE_EXISTS:
            return "resource already exists";

        case DEADLOCK_NO_SPACE:
            return "deadlock table is full";

        default:
            return "unknown deadlock error";
    }
}