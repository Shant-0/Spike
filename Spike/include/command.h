#ifndef SPIKE_COMMAND_H
#define SPIKE_COMMAND_H

#include "kernel.h"
#include "parser.h"

/*
 * ============================================================
 * Command Result
 * ============================================================
 *
 * Returned by command_dispatch() to tell the shell what to do
 * after a command has been processed.
 */

typedef enum
{
    CMD_CONTINUE = 0,
    CMD_EXIT     = 1,
    CMD_ERROR    = -1

} CommandResult;


/*
 * ============================================================
 * Command Dispatcher
 * ============================================================
 *
 * Receives a parsed command and executes the corresponding
 * shell/system operation.
 *
 * Commands currently implemented at this stage:
 *
 *     help
 *     clear
 *     cls
 *     about
 *     version
 *     dashboard
 *     exit
 *     quit
 *
 * Commands belonging to future subsystems are already documented
 * in the help system and will be connected when their respective
 * modules are implemented:
 *
 *     Process:
 *         ps
 *         create
 *         kill
 *         suspend
 *         resume
 *
 *     Scheduler:
 *         schedule
 *         run
 *
 *     Memory:
 *         meminfo
 *         memmap
 *         malloc
 *         free
 *
 *     File system:
 *         ls
 *         pwd
 *         cd
 *         mkdir
 *         rmdir
 *         touch
 *         cat
 *         write
 *         rm
 *
 *     IPC:
 *         send
 *         receive
 *         queues
 *
 *     Synchronization:
 *         mutex
 *         semaphore
 *
 *     Deadlock:
 *         deadlock
 *         recover
 *
 *     Monitoring:
 *         dashboard
 *         log
 */
CommandResult command_dispatch(KernelContext *ctx,
                                const ParsedCommand *cmd);

#endif /* SPIKE_COMMAND_H */