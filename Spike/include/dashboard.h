/*
 * ============================================================
 * File    : dashboard.h
 * Project : myOS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Live system dashboard.
 *
 * Displays:
 *
 *     - process statistics
 *     - CPU statistics
 *     - memory statistics
 *     - disk statistics
 *     - IPC statistics
 *     - synchronization statistics
 *     - deadlock status
 *
 * The dashboard does not own those subsystems.
 * It only displays a snapshot supplied by the kernel.
 * ============================================================
 */

#ifndef MYOS_DASHBOARD_H
#define MYOS_DASHBOARD_H

#include <stddef.h>
#include <pthread.h>


/* ============================================================
 * Dashboard Snapshot
 * ============================================================ */

typedef struct DashboardStats
{
    /* --------------------------------------------------------
     * Process statistics
     * -------------------------------------------------------- */

    int total_processes;

    int ready_processes;

    int running_processes;

    int blocked_processes;

    int terminated_processes;


    /* --------------------------------------------------------
     * CPU statistics
     * -------------------------------------------------------- */

    double cpu_utilization;

    unsigned long long total_ticks;

    int current_pid;


    /* --------------------------------------------------------
     * Memory statistics
     * -------------------------------------------------------- */

    size_t total_memory;

    size_t used_memory;

    size_t free_memory;

    size_t largest_free_block;

    double memory_fragmentation;


    /* --------------------------------------------------------
     * Disk statistics
     * -------------------------------------------------------- */

    size_t total_disk_blocks;

    size_t used_disk_blocks;

    size_t free_disk_blocks;


    /* --------------------------------------------------------
     * IPC statistics
     * -------------------------------------------------------- */

    size_t active_ipc_queues;

    size_t total_ipc_messages;


    /* --------------------------------------------------------
     * Synchronization statistics
     * -------------------------------------------------------- */

    size_t active_semaphores;

    size_t active_mutexes;


    /* --------------------------------------------------------
     * Deadlock statistics
     * -------------------------------------------------------- */

    int deadlock_detected;

    int deadlocked_processes;


    /* --------------------------------------------------------
     * System information
     * -------------------------------------------------------- */

    unsigned long long uptime_seconds;

} DashboardStats;


/* ============================================================
 * Dashboard
 * ============================================================ */

typedef struct Dashboard
{
    DashboardStats stats;

    int running;

    int refresh_interval_ms;

    pthread_mutex_t lock;

} Dashboard;


/* ============================================================
 * Initialization
 * ============================================================ */

Dashboard *dashboard_init(void);

void dashboard_shutdown(
    Dashboard *dashboard
);


/* ============================================================
 * Statistics
 * ============================================================ */

/*
 * Replace the current dashboard snapshot.
 */
void dashboard_update(
    Dashboard *dashboard,
    const DashboardStats *stats
);


/*
 * Obtain a copy of the current snapshot.
 */
void dashboard_get_stats(
    Dashboard *dashboard,
    DashboardStats *stats
);


/* ============================================================
 * Display
 * ============================================================ */

/*
 * Clear the terminal and display the dashboard.
 */
void dashboard_render(
    Dashboard *dashboard
);


/*
 * Display a supplied snapshot without changing dashboard
 * state.
 */
void dashboard_render_stats(
    const DashboardStats *stats
);


/*
 * Print a compact one-line status.
 */
void dashboard_print_compact(
    const DashboardStats *stats
);


/* ============================================================
 * Control
 * ============================================================ */

void dashboard_start(
    Dashboard *dashboard
);

void dashboard_stop(
    Dashboard *dashboard
);

int dashboard_is_running(
    Dashboard *dashboard
);


void dashboard_set_refresh_interval(
    Dashboard *dashboard,
    int milliseconds
);


int dashboard_get_refresh_interval(
    Dashboard *dashboard
);

#endif /* MYOS_DASHBOARD_H */