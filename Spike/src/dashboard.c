/*
 * ============================================================
 * File    : dashboard.c
 * Project : myOS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Implementation of the terminal system dashboard.
 * ============================================================
 */

#include "dashboard.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/* ============================================================
 * Initialization
 * ============================================================ */

Dashboard *dashboard_init(void)
{
    Dashboard *dashboard;

    dashboard =
        calloc(
            1,
            sizeof(*dashboard)
        );

    if (dashboard == NULL)
    {
        return NULL;
    }

    if (pthread_mutex_init(
            &dashboard->lock,
            NULL) != 0)
    {
        free(dashboard);

        return NULL;
    }

    dashboard->running = 0;

    dashboard->refresh_interval_ms = 1000;

    memset(
        &dashboard->stats,
        0,
        sizeof(dashboard->stats)
    );

    dashboard->stats.current_pid = -1;

    return dashboard;
}


/* ============================================================
 * Shutdown
 * ============================================================ */

void dashboard_shutdown(
    Dashboard *dashboard)
{
    if (dashboard == NULL)
    {
        return;
    }

    pthread_mutex_destroy(
        &dashboard->lock
    );

    free(dashboard);
}


/* ============================================================
 * Update
 * ============================================================ */

void dashboard_update(
    Dashboard *dashboard,
    const DashboardStats *stats)
{
    if (dashboard == NULL ||
        stats == NULL)
    {
        return;
    }

    pthread_mutex_lock(
        &dashboard->lock
    );

    dashboard->stats =
        *stats;

    pthread_mutex_unlock(
        &dashboard->lock
    );
}


/* ============================================================
 * Get Statistics
 * ============================================================ */

void dashboard_get_stats(
    Dashboard *dashboard,
    DashboardStats *stats)
{
    if (dashboard == NULL ||
        stats == NULL)
    {
        return;
    }

    pthread_mutex_lock(
        &dashboard->lock
    );

    *stats =
        dashboard->stats;

    pthread_mutex_unlock(
        &dashboard->lock
    );
}


/* ============================================================
 * Render Snapshot
 * ============================================================ */

void dashboard_render_stats(
    const DashboardStats *stats)
{
    if (stats == NULL)
    {
        return;
    }

    /*
     * ANSI escape sequences:
     *
     * \033[2J     clear screen
     * \033[H      move cursor home
     */
    printf(
        "\033[2J\033[H"
    );

    printf(
        "============================================================\n"
    );

    printf(
        "                         myOS DASHBOARD\n"
    );

    printf(
        "============================================================\n"
    );


    /* --------------------------------------------------------
     * System
     * -------------------------------------------------------- */

    printf(
        "\nSYSTEM\n"
    );

    printf(
        "------------------------------------------------------------\n"
    );

    printf(
        "Uptime              : %llu seconds\n",
        stats->uptime_seconds
    );

    printf(
        "CPU utilization     : %.2f%%\n",
        stats->cpu_utilization
    );

    printf(
        "CPU ticks           : %llu\n",
        stats->total_ticks
    );

    if (stats->current_pid >= 0)
    {
        printf(
            "Current PID         : %d\n",
            stats->current_pid
        );
    }
    else
    {
        printf(
            "Current PID         : IDLE\n"
        );
    }


    /* --------------------------------------------------------
     * Processes
     * -------------------------------------------------------- */

    printf(
        "\nPROCESSES\n"
    );

    printf(
        "------------------------------------------------------------\n"
    );

    printf(
        "Total               : %d\n",
        stats->total_processes
    );

    printf(
        "Ready               : %d\n",
        stats->ready_processes
    );

    printf(
        "Running             : %d\n",
        stats->running_processes
    );

    printf(
        "Blocked             : %d\n",
        stats->blocked_processes
    );

    printf(
        "Terminated          : %d\n",
        stats->terminated_processes
    );


    /* --------------------------------------------------------
     * Memory
     * -------------------------------------------------------- */

    printf(
        "\nMEMORY\n"
    );

    printf(
        "------------------------------------------------------------\n"
    );

    printf(
        "Total               : %zu bytes\n",
        stats->total_memory
    );

    printf(
        "Used                : %zu bytes\n",
        stats->used_memory
    );

    printf(
        "Free                : %zu bytes\n",
        stats->free_memory
    );

    printf(
        "Largest free block  : %zu bytes\n",
        stats->largest_free_block
    );

    printf(
        "Fragmentation       : %.2f%%\n",
        stats->memory_fragmentation
    );


    /* --------------------------------------------------------
     * Disk
     * -------------------------------------------------------- */

    printf(
        "\nDISK\n"
    );

    printf(
        "------------------------------------------------------------\n"
    );

    printf(
        "Total blocks        : %zu\n",
        stats->total_disk_blocks
    );

    printf(
        "Used blocks         : %zu\n",
        stats->used_disk_blocks
    );

    printf(
        "Free blocks         : %zu\n",
        stats->free_disk_blocks
    );


    /* --------------------------------------------------------
     * IPC
     * -------------------------------------------------------- */

    printf(
        "\nIPC\n"
    );

    printf(
        "------------------------------------------------------------\n"
    );

    printf(
        "Active queues       : %zu\n",
        stats->active_ipc_queues
    );

    printf(
        "Queued messages     : %zu\n",
        stats->total_ipc_messages
    );


    /* --------------------------------------------------------
     * Synchronization
     * -------------------------------------------------------- */

    printf(
        "\nSYNCHRONIZATION\n"
    );

    printf(
        "------------------------------------------------------------\n"
    );

    printf(
        "Semaphores          : %zu\n",
        stats->active_semaphores
    );

    printf(
        "Mutexes             : %zu\n",
        stats->active_mutexes
    );


    /* --------------------------------------------------------
     * Deadlock
     * -------------------------------------------------------- */

    printf(
        "\nDEADLOCK\n"
    );

    printf(
        "------------------------------------------------------------\n"
    );

    if (stats->deadlock_detected)
    {
        printf(
            "Status              : DEADLOCK DETECTED\n"
        );

        printf(
            "Processes involved  : %d\n",
            stats->deadlocked_processes
        );
    }
    else
    {
        printf(
            "Status              : NO DEADLOCK\n"
        );
    }


    printf(
        "\n============================================================\n"
    );

    printf(
        "Press ENTER to return to shell.\n"
    );

    printf(
        "============================================================\n"
    );

    fflush(stdout);
}


/* ============================================================
 * Render Current Dashboard
 * ============================================================ */

void dashboard_render(
    Dashboard *dashboard)
{
    DashboardStats stats;

    if (dashboard == NULL)
    {
        return;
    }

    dashboard_get_stats(
        dashboard,
        &stats
    );

    dashboard_render_stats(
        &stats
    );
}


/* ============================================================
 * Compact Status
 * ============================================================ */

void dashboard_print_compact(
    const DashboardStats *stats)
{
    if (stats == NULL)
    {
        return;
    }

    printf(
        "[CPU %.1f%%] "
        "[PROC %d] "
        "[MEM %zu/%zu] "
        "[DISK %zu/%zu] "
        "[IPC %zu] "
        "[DEADLOCK %s]\n",

        stats->cpu_utilization,

        stats->total_processes,

        stats->used_memory,
        stats->total_memory,

        stats->used_disk_blocks,
        stats->total_disk_blocks,

        stats->total_ipc_messages,

        stats->deadlock_detected
            ? "YES"
            : "NO"
    );
}


/* ============================================================
 * Start
 * ============================================================ */

void dashboard_start(
    Dashboard *dashboard)
{
    if (dashboard == NULL)
    {
        return;
    }

    pthread_mutex_lock(
        &dashboard->lock
    );

    dashboard->running = 1;

    pthread_mutex_unlock(
        &dashboard->lock
    );
}


/* ============================================================
 * Stop
 * ============================================================ */

void dashboard_stop(
    Dashboard *dashboard)
{
    if (dashboard == NULL)
    {
        return;
    }

    pthread_mutex_lock(
        &dashboard->lock
    );

    dashboard->running = 0;

    pthread_mutex_unlock(
        &dashboard->lock
    );
}


/* ============================================================
 * Running State
 * ============================================================ */

int dashboard_is_running(
    Dashboard *dashboard)
{
    int running;

    if (dashboard == NULL)
    {
        return 0;
    }

    pthread_mutex_lock(
        &dashboard->lock
    );

    running =
        dashboard->running;

    pthread_mutex_unlock(
        &dashboard->lock
    );

    return running;
}


/* ============================================================
 * Refresh Interval
 * ============================================================ */

void dashboard_set_refresh_interval(
    Dashboard *dashboard,
    int milliseconds)
{
    if (dashboard == NULL ||
        milliseconds <= 0)
    {
        return;
    }

    pthread_mutex_lock(
        &dashboard->lock
    );

    dashboard->refresh_interval_ms =
        milliseconds;

    pthread_mutex_unlock(
        &dashboard->lock
    );
}


int dashboard_get_refresh_interval(
    Dashboard *dashboard)
{
    int interval;

    if (dashboard == NULL)
    {
        return 1000;
    }

    pthread_mutex_lock(
        &dashboard->lock
    );

    interval =
        dashboard->refresh_interval_ms;

    pthread_mutex_unlock(
        &dashboard->lock
    );

    return interval;
}