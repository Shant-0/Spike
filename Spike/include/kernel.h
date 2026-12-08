#ifndef SPIKE_KERNEL_H
#define SPIKE_KERNEL_H

#include <stdatomic.h>

typedef struct ProcessTable ProcessTable;
typedef struct Scheduler Scheduler;
typedef struct MemoryManager MemoryManager;
typedef struct FileSystem FileSystem;
typedef struct Disk Disk;
typedef struct IPCManager IPCManager;
typedef struct SyncManager SyncManager;
typedef struct DeadlockManager DeadlockManager;
typedef struct Dashboard Dashboard;

typedef struct KernelContext
{
    Disk *disk;
    FileSystem *filesystem;
    MemoryManager *memory_manager;
    ProcessTable *process_table;
    Scheduler *scheduler;
    IPCManager *ipc_manager;
    SyncManager *sync_manager;
    DeadlockManager *deadlock_manager;
    Dashboard *dashboard;
    atomic_int running;
} KernelContext;

KernelContext *kernel_boot(void);
void kernel_shutdown(KernelContext *ctx);

#endif
