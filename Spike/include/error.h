/*
 * ============================================================
 * File    : error.h
 * Project : myOS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Centralized error handling for the OS simulator.
 *
 * Modules can return an ErrorCode and use the helper
 * functions to convert errors into readable messages.
 * ============================================================
 */

#ifndef MYOS_ERROR_H
#define MYOS_ERROR_H

#include <stddef.h>


/* ============================================================
 * Error Codes
 * ============================================================ */

typedef enum
{
    ERROR_NONE = 0,

    /* --------------------------------------------------------
     * General errors
     * -------------------------------------------------------- */

    ERROR_UNKNOWN,
    ERROR_INVALID_ARGUMENT,
    ERROR_NULL_POINTER,
    ERROR_OUT_OF_MEMORY,
    ERROR_NOT_INITIALIZED,
    ERROR_ALREADY_INITIALIZED,


    /* --------------------------------------------------------
     * Input errors
     * -------------------------------------------------------- */

    ERROR_INVALID_INPUT,
    ERROR_INVALID_COMMAND,
    ERROR_INVALID_NUMBER,
    ERROR_TOO_LONG,
    ERROR_TOO_MANY_ARGUMENTS,


    /* --------------------------------------------------------
     * Process errors
     * -------------------------------------------------------- */

    ERROR_PROCESS_NOT_FOUND,
    ERROR_PROCESS_ALREADY_EXISTS,
    ERROR_PROCESS_TABLE_FULL,
    ERROR_INVALID_PID,
    ERROR_PROCESS_NOT_RUNNING,
    ERROR_PROCESS_ALREADY_TERMINATED,


    /* --------------------------------------------------------
     * Scheduler errors
     * -------------------------------------------------------- */

    ERROR_NO_READY_PROCESS,
    ERROR_INVALID_SCHEDULING_ALGORITHM,
    ERROR_SCHEDULER_NOT_RUNNING,


    /* --------------------------------------------------------
     * Memory errors
     * -------------------------------------------------------- */

    ERROR_MEMORY_FULL,
    ERROR_MEMORY_NOT_FOUND,
    ERROR_MEMORY_BLOCK_NOT_FOUND,
    ERROR_MEMORY_INVALID_SIZE,
    ERROR_MEMORY_DOUBLE_FREE,


    /* --------------------------------------------------------
     * Filesystem errors
     * -------------------------------------------------------- */

    ERROR_FILE_NOT_FOUND,
    ERROR_FILE_ALREADY_EXISTS,
    ERROR_DIRECTORY_NOT_FOUND,
    ERROR_DIRECTORY_ALREADY_EXISTS,
    ERROR_FILE_SYSTEM_FULL,
    ERROR_INVALID_PATH,
    ERROR_PERMISSION_DENIED,


    /* --------------------------------------------------------
     * Disk errors
     * -------------------------------------------------------- */

    ERROR_DISK_ERROR,
    ERROR_INVALID_BLOCK,
    ERROR_NO_FREE_BLOCK,
    ERROR_BLOCK_NOT_ALLOCATED,


    /* --------------------------------------------------------
     * IPC errors
     * -------------------------------------------------------- */

    ERROR_QUEUE_NOT_FOUND,
    ERROR_QUEUE_FULL,
    ERROR_QUEUE_EMPTY,
    ERROR_QUEUE_ALREADY_EXISTS,
    ERROR_MESSAGE_TOO_LARGE,


    /* --------------------------------------------------------
     * Synchronization errors
     * -------------------------------------------------------- */

    ERROR_SEMAPHORE_NOT_FOUND,
    ERROR_MUTEX_NOT_FOUND,
    ERROR_RESOURCE_UNAVAILABLE,
    ERROR_MUTEX_BUSY,
    ERROR_MUTEX_NOT_OWNER,


    /* --------------------------------------------------------
     * Deadlock errors
     * -------------------------------------------------------- */

    ERROR_DEADLOCK_DETECTED,
    ERROR_DEADLOCK_NO_VICTIM,
    ERROR_RESOURCE_NOT_FOUND,


    /* --------------------------------------------------------
     * System errors
     * -------------------------------------------------------- */

    ERROR_KERNEL_NOT_INITIALIZED,
    ERROR_KERNEL_ALREADY_RUNNING,
    ERROR_SYSTEM_SHUTDOWN,
    ERROR_OPERATION_FAILED

} ErrorCode;


/* ============================================================
 * Error Information
 * ============================================================ */

typedef struct ErrorInfo
{
    ErrorCode code;

    char message[256];

    const char *module;

} ErrorInfo;


/* ============================================================
 * Error Functions
 * ============================================================ */

/*
 * Convert an error code to a constant readable string.
 */
const char *error_string(
    ErrorCode code
);


/*
 * Create an ErrorInfo structure.
 */
ErrorInfo error_create(
    ErrorCode code,
    const char *module
);


/*
 * Store the most recent error for the current thread.
 */
void error_set(
    ErrorCode code,
    const char *module
);


/*
 * Retrieve the most recent error for the current thread.
 */
ErrorInfo error_get(void);


/*
 * Clear the current error.
 */
void error_clear(void);


/*
 * Return the current error code.
 */
ErrorCode error_last(void);


/*
 * Return 1 if an error is currently stored.
 */
int error_has_occurred(void);


/*
 * Print an error to stderr.
 */
void error_print(
    ErrorCode code,
    const char *module
);


/*
 * Print the currently stored error.
 */
void error_print_last(void);

#endif /* MYOS_ERROR_H */