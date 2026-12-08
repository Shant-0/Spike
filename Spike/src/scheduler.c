/*
 * ============================================================
 * File    : scheduler.c
 * Project : Spike OS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Implementation of:
 *
 *     FCFS
 *     Round Robin
 *     Priority Scheduling
 *
 * The scheduler runs in a background pthread and operates on
 * the ProcessTable provided by process.c.
 * ============================================================
 */

#include "scheduler.h"

#include "config.h"
#include "logger.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>


/* ============================================================
 * Internal Constants
 * ============================================================ */

/*
 * Default Round Robin quantum.
 *
 * One scheduler cycle consumes one unit of process burst time.
 */
#define DEFAULT_TIME_QUANTUM  3


/*
 * Scheduler sleep interval.
 *
 * We intentionally keep this small enough to make the simulator
 * feel live without consuming excessive CPU.
 */
#define SCHEDULER_SLEEP_MS    100


/* ============================================================
 * Internal Helpers
 * ============================================================ */

/*
 * Sleep for a number of milliseconds.
 *
 * nanosleep() is used instead of busy waiting.
 */
static void sleep_ms(long milliseconds)
{
    struct timespec request;

    if (milliseconds <= 0)
    {
        return;
    }

    request.tv_sec =
        milliseconds / 1000;

    request.tv_nsec =
        (milliseconds % 1000) * 1000000L;

    /*
     * Retry if nanosleep is interrupted.
     */
    while (nanosleep(&request, &request) != 0)
    {
        /*
         * request contains the remaining time.
         */
    }
}


/*
 * Check whether an algorithm value is valid.
 */
static int valid_algorithm(SchedulerAlgorithm algorithm)
{
    return algorithm >= SCHEDULER_FCFS &&
           algorithm <= SCHEDULER_PRIORITY;
}


/*
 * Find the next process using FCFS.
 *
 * Since ProcessTable exposes process_get() but does not expose
 * its internal array, we search through the PID range.
 *
 * The simulator has a maximum PID of 9999, so this is perfectly
 * acceptable for a teaching project.
 *
 * FCFS selects the READY process with the earliest creation time.
 */
static int select_fcfs(Scheduler *scheduler)
{
    PCB candidate;
    PCB best;
    int found = 0;

    if (scheduler == NULL ||
        scheduler->process_table == NULL)
    {
        return -1;
    }

    memset(&best, 0, sizeof(best));

    for (int pid = 1; pid <= 9999; ++pid)
    {
        if (process_get(
                scheduler->process_table,
                pid,
                &candidate) != 0)
        {
            continue;
        }

        if (candidate.state != PROCESS_READY)
        {
            continue;
        }

        if (!found)
        {
            best = candidate;
            found = 1;
            continue;
        }

        /*
         * Earlier creation time wins.
         *
         * PID is used as a deterministic tie-breaker.
         */
        if (candidate.created_at < best.created_at ||
            (candidate.created_at == best.created_at &&
             candidate.pid < best.pid))
        {
            best = candidate;
        }
    }

    return found ? best.pid : -1;
}


/*
 * Find the highest-priority READY process.
 *
 * Priority 1 is highest.
 */
static int select_priority(Scheduler *scheduler)
{
    PCB candidate;
    PCB best;
    int found = 0;

    if (scheduler == NULL ||
        scheduler->process_table == NULL)
    {
        return -1;
    }

    memset(&best, 0, sizeof(best));

    for (int pid = 1; pid <= 9999; ++pid)
    {
        if (process_get(
                scheduler->process_table,
                pid,
                &candidate) != 0)
        {
            continue;
        }

        if (candidate.state != PROCESS_READY)
        {
            continue;
        }

        if (!found)
        {
            best = candidate;
            found = 1;
            continue;
        }

        /*
         * Lower numerical priority means higher priority.
         */
        if (candidate.priority < best.priority)
        {
            best = candidate;
            continue;
        }

        /*
         * If priorities are equal, use creation time.
         */
        if (candidate.priority == best.priority &&
            candidate.created_at < best.created_at)
        {
            best = candidate;
        }
    }

    return found ? best.pid : -1;
}


/*
 * Find the next READY process for Round Robin.
 *
 * The scheduler uses current_pid as the starting point and
 * searches forward through the PID space, wrapping around.
 *
 * This provides a simple circular ready queue without requiring
 * another queue data structure.
 */
static int select_round_robin(Scheduler *scheduler)
{
    PCB candidate;
    int start_pid;
    int pid;

    if (scheduler == NULL ||
        scheduler->process_table == NULL)
    {
        return -1;
    }

    start_pid = scheduler->current_pid;

    if (start_pid < 1)
    {
        start_pid = 1;
    }
    else
    {
        start_pid++;

        if (start_pid > 9999)
        {
            start_pid = 1;
        }
    }

    pid = start_pid;

    do
    {
        if (process_get(
                scheduler->process_table,
                pid,
                &candidate) == 0)
        {
            if (candidate.state == PROCESS_READY)
            {
                return candidate.pid;
            }
        }

        pid++;

        if (pid > 9999)
        {
            pid = 1;
        }

    } while (pid != start_pid);

    return -1;
}


/*
 * Select a process according to the current algorithm.
 *
 * Caller does not need to hold scheduler->lock.
 */
static int select_next_process(Scheduler *scheduler)
{
    SchedulerAlgorithm algorithm;

    if (scheduler == NULL)
    {
        return -1;
    }

    pthread_mutex_lock(&scheduler->lock);

    algorithm = scheduler->algorithm;

    pthread_mutex_unlock(&scheduler->lock);


    switch (algorithm)
    {
        case SCHEDULER_FCFS:
            return select_fcfs(scheduler);

        case SCHEDULER_ROUND_ROBIN:
            return select_round_robin(scheduler);

        case SCHEDULER_PRIORITY:
            return select_priority(scheduler);

        default:
            return -1;
    }
}


/*
 * Execute a single CPU time unit.
 */
static int execute_process_tick(
    Scheduler *scheduler,
    int pid)
{
    PCB process;
    int quantum;
    int execution_time;


    if (scheduler == NULL ||
        scheduler->process_table == NULL ||
        pid <= 0)
    {
        return -1;
    }


    /*
     * Get a snapshot of the PCB.
     */
    if (process_get(
            scheduler->process_table,
            pid,
            &process) != 0)
    {
        return -1;
    }


    /*
     * The process may have been terminated or suspended
     * between selection and execution.
     */
    if (process.state != PROCESS_READY &&
        process.state != PROCESS_RUNNING)
    {
        return 0;
    }


    /*
     * Move process into RUNNING state.
     */
    if (process.state == PROCESS_READY)
    {
        if (process_set_state(
                scheduler->process_table,
                pid,
                PROCESS_RUNNING) != 0)
        {
            return -1;
        }

        process_increment_context_switches(
            scheduler->process_table,
            pid
        );

        pthread_mutex_lock(&scheduler->lock);

        scheduler->context_switches++;
        scheduler->current_pid = pid;

        pthread_mutex_unlock(&scheduler->lock);
    }


    /*
     * One scheduler cycle consumes one unit of CPU burst.
     */
    execution_time = 1;

    if (process_consume_burst(
            scheduler->process_table,
            pid,
            execution_time) != 0)
    {
        return -1;
    }


    pthread_mutex_lock(&scheduler->lock);

    scheduler->total_ticks++;

    quantum = scheduler->time_quantum;

    pthread_mutex_unlock(&scheduler->lock);


    /*
     * Get the updated process state.
     */
    if (process_get(
            scheduler->process_table,
            pid,
            &process) != 0)
    {
        return -1;
    }


    /*
     * Process has completed its CPU burst.
     */
    if (process.remaining_time <= 0)
    {
        process_set_state(
            scheduler->process_table,
            pid,
            PROCESS_TERMINATED
        );

        pthread_mutex_lock(&scheduler->lock);

        scheduler->current_pid = -1;

        pthread_mutex_unlock(&scheduler->lock);


        logger_log(
            LOG_INFO,
            "Scheduler: PID=%d completed execution.",
            pid
        );

        return 1;
    }


    /*
     * Round Robin:
     *
     * We deliberately execute one unit per scheduler cycle.
     * The scheduler's quantum determines how many consecutive
     * units a process receives before being returned to READY.
     *
     * Since the background scheduler calls this function once
     * per tick, we track the quantum through the current process'
     * CPU time modulo quantum.
     */
    if (scheduler_get_algorithm(scheduler) ==
        SCHEDULER_ROUND_ROBIN)
    {
        if (quantum <= 0)
        {
            quantum = DEFAULT_TIME_QUANTUM;
        }

        if (process.cpu_time % (unsigned long)quantum == 0)
        {
            process_set_state(
                scheduler->process_table,
                pid,
                PROCESS_READY
            );

            pthread_mutex_lock(&scheduler->lock);

            scheduler->current_pid = pid;

            pthread_mutex_unlock(&scheduler->lock);

            return 1;
        }
    }


    /*
     * FCFS and Priority keep the process running until its burst
     * completes.
     *
     * The state remains RUNNING.
     */
    return 1;
}


/* ============================================================
 * Scheduler Thread
 * ============================================================ */

static void *scheduler_thread_main(void *argument)
{
    Scheduler *scheduler =
        (Scheduler *)argument;


    if (scheduler == NULL)
    {
        return NULL;
    }


    logger_log(
        LOG_INFO,
        "Scheduler thread started."
    );


    while (atomic_load(&scheduler->running))
    {
        int pid;

        pid = select_next_process(scheduler);

        if (pid > 0)
        {
            execute_process_tick(
                scheduler,
                pid
            );
        }
        else
        {
            /*
             * No READY processes.
             *
             * If a process is currently RUNNING under FCFS or
             * Priority, continue executing it.
             */
            int current;

            pthread_mutex_lock(&scheduler->lock);

            current = scheduler->current_pid;

            pthread_mutex_unlock(&scheduler->lock);

            if (current > 0)
            {
                execute_process_tick(
                    scheduler,
                    current
                );
            }
        }

        sleep_ms(SCHEDULER_SLEEP_MS);
    }


    logger_log(
        LOG_INFO,
        "Scheduler thread stopped."
    );


    return NULL;
}


/* ============================================================
 * Initialization
 * ============================================================ */

Scheduler *scheduler_init(ProcessTable *process_table)
{
    Scheduler *scheduler;


    if (process_table == NULL)
    {
        logger_log(
            LOG_ERROR,
            "Scheduler initialization failed: "
            "NULL process table."
        );

        return NULL;
    }


    scheduler =
        calloc(1, sizeof(*scheduler));

    if (scheduler == NULL)
    {
        logger_log(
            LOG_ERROR,
            "Failed to allocate scheduler."
        );

        return NULL;
    }


    /*
     * Initialize scheduler mutex.
     */
    if (pthread_mutex_init(
            &scheduler->lock,
            NULL) != 0)
    {
        logger_log(
            LOG_ERROR,
            "Failed to initialize scheduler mutex."
        );

        free(scheduler);

        return NULL;
    }


    scheduler->process_table = process_table;

    scheduler->algorithm =
        SCHEDULER_FCFS;

    scheduler->time_quantum =
        DEFAULT_TIME_QUANTUM;

    scheduler->total_ticks = 0;

    scheduler->context_switches = 0;

    scheduler->current_pid = -1;

    atomic_init(
        &scheduler->running,
        0
    );

    atomic_init(
        &scheduler->thread_started,
        0
    );


    logger_log(
        LOG_INFO,
        "Scheduler initialized. Algorithm=FCFS quantum=%d.",
        DEFAULT_TIME_QUANTUM
    );


    return scheduler;
}


/* ============================================================
 * Start
 * ============================================================ */

int scheduler_start(Scheduler *scheduler)
{
    if (scheduler == NULL)
    {
        return -1;
    }


    /*
     * Prevent starting an already-running scheduler.
     */
    if (atomic_load(&scheduler->running))
    {
        return 0;
    }


    atomic_store(
        &scheduler->running,
        1
    );


    if (pthread_create(
            &scheduler->thread,
            NULL,
            scheduler_thread_main,
            scheduler) != 0)
    {
        atomic_store(
            &scheduler->running,
            0
        );

        logger_log(
            LOG_ERROR,
            "Failed to create scheduler thread."
        );

        return -1;
    }


    atomic_store(
        &scheduler->thread_started,
        1
    );


    logger_log(
        LOG_INFO,
        "Scheduler started."
    );


    return 0;
}


/* ============================================================
 * Stop
 * ============================================================ */

int scheduler_stop(Scheduler *scheduler)
{
    if (scheduler == NULL)
    {
        return -1;
    }


    /*
     * If it isn't running, there is nothing to stop.
     */
    if (!atomic_load(&scheduler->running))
    {
        return 0;
    }


    atomic_store(
        &scheduler->running,
        0
    );


    /*
     * Wait for the scheduler thread to finish.
     */
    if (atomic_load(&scheduler->thread_started))
    {
        pthread_join(
            scheduler->thread,
            NULL
        );

        atomic_store(
            &scheduler->thread_started,
            0
        );
    }


    pthread_mutex_lock(&scheduler->lock);

    scheduler->current_pid = -1;

    pthread_mutex_unlock(&scheduler->lock);


    logger_log(
        LOG_INFO,
        "Scheduler stopped."
    );


    return 0;
}


/* ============================================================
 * Shutdown
 * ============================================================ */

void scheduler_shutdown(Scheduler *scheduler)
{
    if (scheduler == NULL)
    {
        return;
    }


    /*
     * Always stop the thread before destroying the mutex.
     */
    scheduler_stop(scheduler);


    logger_log(
        LOG_INFO,
        "Scheduler shutting down."
    );


    pthread_mutex_destroy(
        &scheduler->lock
    );


    free(scheduler);
}


/* ============================================================
 * Algorithm Selection
 * ============================================================ */

int scheduler_set_algorithm(
    Scheduler *scheduler,
    SchedulerAlgorithm algorithm)
{
    if (scheduler == NULL ||
        !valid_algorithm(algorithm))
    {
        return -1;
    }


    pthread_mutex_lock(&scheduler->lock);

    scheduler->algorithm = algorithm;

    pthread_mutex_unlock(&scheduler->lock);


    logger_log(
        LOG_INFO,
        "Scheduler algorithm changed to %s.",
        scheduler_algorithm_string(algorithm)
    );


    return 0;
}


/*
 * Get current algorithm.
 */
SchedulerAlgorithm scheduler_get_algorithm(
    Scheduler *scheduler)
{
    SchedulerAlgorithm algorithm;


    if (scheduler == NULL)
    {
        return SCHEDULER_FCFS;
    }


    pthread_mutex_lock(&scheduler->lock);

    algorithm = scheduler->algorithm;

    pthread_mutex_unlock(&scheduler->lock);


    return algorithm;
}


/*
 * Algorithm name.
 */
const char *scheduler_algorithm_string(
    SchedulerAlgorithm algorithm)
{
    switch (algorithm)
    {
        case SCHEDULER_FCFS:
            return "FCFS";

        case SCHEDULER_ROUND_ROBIN:
            return "ROUND ROBIN";

        case SCHEDULER_PRIORITY:
            return "PRIORITY";

        default:
            return "UNKNOWN";
    }
}


/* ============================================================
 * Round Robin Quantum
 * ============================================================ */

int scheduler_set_quantum(
    Scheduler *scheduler,
    int quantum)
{
    if (scheduler == NULL ||
        quantum <= 0)
    {
        return -1;
    }


    pthread_mutex_lock(&scheduler->lock);

    scheduler->time_quantum = quantum;

    pthread_mutex_unlock(&scheduler->lock);


    logger_log(
        LOG_INFO,
        "Round Robin quantum changed to %d.",
        quantum
    );


    return 0;
}


int scheduler_get_quantum(
    Scheduler *scheduler)
{
    int quantum;


    if (scheduler == NULL)
    {
        return DEFAULT_TIME_QUANTUM;
    }


    pthread_mutex_lock(&scheduler->lock);

    quantum = scheduler->time_quantum;

    pthread_mutex_unlock(&scheduler->lock);


    return quantum;
}


/* ============================================================
 * Manual Scheduling
 * ============================================================ */

int scheduler_run_once(Scheduler *scheduler)
{
    int pid;


    if (scheduler == NULL)
    {
        return -1;
    }


    pid = select_next_process(scheduler);


    if (pid < 0)
    {
        return 0;
    }


    if (execute_process_tick(
            scheduler,
            pid) < 0)
    {
        return -1;
    }


    return 1;
}


/* ============================================================
 * Current Process
 * ============================================================ */

int scheduler_current_pid(
    Scheduler *scheduler)
{
    int pid;


    if (scheduler == NULL)
    {
        return -1;
    }


    pthread_mutex_lock(&scheduler->lock);

    pid = scheduler->current_pid;

    pthread_mutex_unlock(&scheduler->lock);


    return pid;
}


/* ============================================================
 * Statistics
 * ============================================================ */

unsigned long scheduler_total_ticks(
    Scheduler *scheduler)
{
    unsigned long ticks;


    if (scheduler == NULL)
    {
        return 0;
    }


    pthread_mutex_lock(&scheduler->lock);

    ticks = scheduler->total_ticks;

    pthread_mutex_unlock(&scheduler->lock);


    return ticks;
}


unsigned long scheduler_context_switches(
    Scheduler *scheduler)
{
    unsigned long switches;


    if (scheduler == NULL)
    {
        return 0;
    }


    pthread_mutex_lock(&scheduler->lock);

    switches = scheduler->context_switches;

    pthread_mutex_unlock(&scheduler->lock);


    return switches;
}


/* ============================================================
 * Status
 * ============================================================ */

void scheduler_print_status(
    Scheduler *scheduler)
{
    SchedulerAlgorithm algorithm;
    int quantum;
    int current_pid;
    unsigned long ticks;
    unsigned long switches;
    int running;


    if (scheduler == NULL)
    {
        printf("Scheduler is unavailable.\n");
        return;
    }


    pthread_mutex_lock(&scheduler->lock);

    algorithm = scheduler->algorithm;
    quantum = scheduler->time_quantum;
    current_pid = scheduler->current_pid;
    ticks = scheduler->total_ticks;
    switches = scheduler->context_switches;

    pthread_mutex_unlock(&scheduler->lock);


    running =
        atomic_load(&scheduler->running);


    printf("\n");
    printf("============================================\n");
    printf("              SCHEDULER STATUS              \n");
    printf("============================================\n");

    printf(
        "Algorithm          : %s\n",
        scheduler_algorithm_string(algorithm)
    );

    printf(
        "Round Robin Quantum: %d\n",
        quantum
    );

    printf(
        "Status             : %s\n",
        running ? "RUNNING" : "STOPPED"
    );

    printf(
        "Current PID        : %d\n",
        current_pid
    );

    printf(
        "Scheduler Ticks    : %lu\n",
        ticks
    );

    printf(
        "Context Switches   : %lu\n",
        switches
    );

    printf("============================================\n");
    printf("\n");
}