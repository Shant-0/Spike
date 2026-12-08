/*
 * ============================================================
 * File    : error.c
 * Project : myOS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Centralized error handling implementation.
 * ============================================================
 */

#include "error.h"

#include <stdio.h>
#include <string.h>


/* ============================================================
 * Thread-Local Error State
 * ============================================================ */

static _Thread_local ErrorInfo last_error =
{
    ERROR_NONE,
    "",
    NULL
};


/* ============================================================
 * Error String
 * ============================================================ */

const char *error_string(
    ErrorCode code)
{
    switch (code)
    {
        /* ----------------------------------------------------
         * General
         * ---------------------------------------------------- */

        case ERROR_NONE:
            return "No error";

        case ERROR_UNKNOWN:
            return "Unknown error";

        case ERROR_INVALID_ARGUMENT:
            return "Invalid argument";

        case ERROR_NULL_POINTER:
            return "Null pointer";

        case ERROR_OUT_OF_MEMORY:
            return "Out of memory";

        case ERROR_NOT_INITIALIZED:
            return "Component not initialized";

        case ERROR_ALREADY_INITIALIZED:
            return "Component already initialized";


        /* ----------------------------------------------------
         * Input
         * ---------------------------------------------------- */

        case ERROR_INVALID_INPUT:
            return "Invalid input";

        case ERROR_INVALID_COMMAND:
            return "Invalid command";

        case ERROR_INVALID_NUMBER:
            return "Invalid number";

        case ERROR_TOO_LONG:
            return "Input is too long";

        case ERROR_TOO_MANY_ARGUMENTS:
            return "Too many arguments";


        /* ----------------------------------------------------
         * Process
         * ---------------------------------------------------- */

        case ERROR_PROCESS_NOT_FOUND:
            return "Process not found";

        case ERROR_PROCESS_ALREADY_EXISTS:
            return "Process already exists";

        case ERROR_PROCESS_TABLE_FULL:
            return "Process table is full";

        case ERROR_INVALID_PID:
            return "Invalid process ID";

        case ERROR_PROCESS_NOT_RUNNING:
            return "Process is not running";

        case ERROR_PROCESS_ALREADY_TERMINATED:
            return "Process has already terminated";


        /* ----------------------------------------------------
         * Scheduler
         * ---------------------------------------------------- */

        case ERROR_NO_READY_PROCESS:
            return "No ready process";

        case ERROR_INVALID_SCHEDULING_ALGORITHM:
            return "Invalid scheduling algorithm";

        case ERROR_SCHEDULER_NOT_RUNNING:
            return "Scheduler is not running";


        /* ----------------------------------------------------
         * Memory
         * ---------------------------------------------------- */

        case ERROR_MEMORY_FULL:
            return "Memory is full";

        case ERROR_MEMORY_NOT_FOUND:
            return "Memory allocation not found";

        case ERROR_MEMORY_BLOCK_NOT_FOUND:
            return "Memory block not found";

        case ERROR_MEMORY_INVALID_SIZE:
            return "Invalid memory size";

        case ERROR_MEMORY_DOUBLE_FREE:
            return "Memory block already freed";


        /* ----------------------------------------------------
         * Filesystem
         * ---------------------------------------------------- */

        case ERROR_FILE_NOT_FOUND:
            return "File not found";

        case ERROR_FILE_ALREADY_EXISTS:
            return "File already exists";

        case ERROR_DIRECTORY_NOT_FOUND:
            return "Directory not found";

        case ERROR_DIRECTORY_ALREADY_EXISTS:
            return "Directory already exists";

        case ERROR_FILE_SYSTEM_FULL:
            return "Filesystem is full";

        case ERROR_INVALID_PATH:
            return "Invalid path";

        case ERROR_PERMISSION_DENIED:
            return "Permission denied";


        /* ----------------------------------------------------
         * Disk
         * ---------------------------------------------------- */

        case ERROR_DISK_ERROR:
            return "Disk error";

        case ERROR_INVALID_BLOCK:
            return "Invalid disk block";

        case ERROR_NO_FREE_BLOCK:
            return "No free disk block";

        case ERROR_BLOCK_NOT_ALLOCATED:
            return "Disk block is not allocated";


        /* ----------------------------------------------------
         * IPC
         * ---------------------------------------------------- */

        case ERROR_QUEUE_NOT_FOUND:
            return "IPC queue not found";

        case ERROR_QUEUE_FULL:
            return "IPC queue is full";

        case ERROR_QUEUE_EMPTY:
            return "IPC queue is empty";

        case ERROR_QUEUE_ALREADY_EXISTS:
            return "IPC queue already exists";

        case ERROR_MESSAGE_TOO_LARGE:
            return "IPC message is too large";


        /* ----------------------------------------------------
         * Synchronization
         * ---------------------------------------------------- */

        case ERROR_SEMAPHORE_NOT_FOUND:
            return "Semaphore not found";

        case ERROR_MUTEX_NOT_FOUND:
            return "Mutex not found";

        case ERROR_RESOURCE_UNAVAILABLE:
            return "Resource unavailable";

        case ERROR_MUTEX_BUSY:
            return "Mutex is busy";

        case ERROR_MUTEX_NOT_OWNER:
            return "Process does not own the mutex";


        /* ----------------------------------------------------
         * Deadlock
         * ---------------------------------------------------- */

        case ERROR_DEADLOCK_DETECTED:
            return "Deadlock detected";

        case ERROR_DEADLOCK_NO_VICTIM:
            return "No deadlock recovery victim found";

        case ERROR_RESOURCE_NOT_FOUND:
            return "Resource not found";


        /* ----------------------------------------------------
         * System
         * ---------------------------------------------------- */

        case ERROR_KERNEL_NOT_INITIALIZED:
            return "Kernel is not initialized";

        case ERROR_KERNEL_ALREADY_RUNNING:
            return "Kernel is already running";

        case ERROR_SYSTEM_SHUTDOWN:
            return "System is shutting down";

        case ERROR_OPERATION_FAILED:
            return "Operation failed";


        default:
            return "Unknown error code";
    }
}


/* ============================================================
 * Create Error
 * ============================================================ */

ErrorInfo error_create(
    ErrorCode code,
    const char *module)
{
    ErrorInfo info;

    memset(
        &info,
        0,
        sizeof(info)
    );

    info.code =
        code;

    info.module =
        module;

    snprintf(
        info.message,
        sizeof(info.message),
        "%s",
        error_string(code)
    );

    return info;
}


/* ============================================================
 * Set Error
 * ============================================================ */

void error_set(
    ErrorCode code,
    const char *module)
{
    last_error =
        error_create(
            code,
            module
        );
}


/* ============================================================
 * Get Error
 * ============================================================ */

ErrorInfo error_get(void)
{
    return last_error;
}


/* ============================================================
 * Clear Error
 * ============================================================ */

void error_clear(void)
{
    memset(
        &last_error,
        0,
        sizeof(last_error)
    );

    last_error.code =
        ERROR_NONE;
}


/* ============================================================
 * Last Error Code
 * ============================================================ */

ErrorCode error_last(void)
{
    return last_error.code;
}


/* ============================================================
 * Has Error
 * ============================================================ */

int error_has_occurred(void)
{
    return last_error.code !=
           ERROR_NONE;
}


/* ============================================================
 * Print Error
 * ============================================================ */

void error_print(
    ErrorCode code,
    const char *module)
{
    if (code == ERROR_NONE)
    {
        return;
    }

    if (module != NULL &&
        module[0] != '\0')
    {
        fprintf(
            stderr,
            "[ERROR] [%s] %s\n",
            module,
            error_string(code)
        );
    }
    else
    {
        fprintf(
            stderr,
            "[ERROR] %s\n",
            error_string(code)
        );
    }
}


/* ============================================================
 * Print Last Error
 * ============================================================ */

void error_print_last(void)
{
    if (!error_has_occurred())
    {
        return;
    }

    error_print(
        last_error.code,
        last_error.module
    );
}