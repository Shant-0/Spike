#include "kernel.h"
#include "config.h"
#include "logger.h"
#include "process.h"
#include "scheduler.h"
#include "memory.h"
#include "filesystem.h"
#include "disk.h"
#include "ipc.h"
#include "sync.h"
#include "deadlock.h"
#include "dashboard.h"

#include <stdlib.h>

static void kernel_cleanup_partial(KernelContext *ctx)
{
    if (!ctx) return;
    if (ctx->scheduler) scheduler_stop(ctx->scheduler);
    if (ctx->dashboard) { dashboard_stop(ctx->dashboard); dashboard_shutdown(ctx->dashboard); ctx->dashboard=NULL; }
    if (ctx->deadlock_manager) { deadlock_shutdown(ctx->deadlock_manager); ctx->deadlock_manager=NULL; }
    if (ctx->sync_manager) { sync_shutdown(ctx->sync_manager); ctx->sync_manager=NULL; }
    if (ctx->ipc_manager) { ipc_shutdown(ctx->ipc_manager); ctx->ipc_manager=NULL; }
    if (ctx->scheduler) { scheduler_shutdown(ctx->scheduler); ctx->scheduler=NULL; }
    if (ctx->process_table) { process_table_shutdown(ctx->process_table); ctx->process_table=NULL; }
    if (ctx->memory_manager) { memory_shutdown(ctx->memory_manager); ctx->memory_manager=NULL; }
    if (ctx->filesystem) { filesystem_shutdown(ctx->filesystem); ctx->filesystem=NULL; }
    if (ctx->disk) { disk_shutdown(ctx->disk); ctx->disk=NULL; }
}

KernelContext *kernel_boot(void)
{
    KernelContext *ctx = calloc(1, sizeof(*ctx));
    if (!ctx) { log_error("kernel_boot: failed to allocate KernelContext"); return NULL; }
    atomic_init(&ctx->running, 1);
    logger_log(LOG_INFO, "Spike v%s booting...", SPIKE_VERSION);

    ctx->disk = disk_init();
    if (!ctx->disk) goto fail;
    ctx->filesystem = filesystem_init(ctx->disk);
    if (!ctx->filesystem) goto fail;
    ctx->memory_manager = memory_init();
    if (!ctx->memory_manager) goto fail;
    ctx->process_table = process_table_init();
    if (!ctx->process_table) goto fail;
    ctx->scheduler = scheduler_init(ctx->process_table);
    if (!ctx->scheduler) goto fail;
    ctx->ipc_manager = ipc_init();
    if (!ctx->ipc_manager) goto fail;
    ctx->sync_manager = sync_init();
    if (!ctx->sync_manager) goto fail;
    ctx->deadlock_manager = deadlock_init();
    if (!ctx->deadlock_manager) goto fail;
    ctx->dashboard = dashboard_init();
    if (!ctx->dashboard) goto fail;

    if (scheduler_start(ctx->scheduler) != 0) goto fail;
    logger_log(LOG_INFO, "Spike boot complete.");
    return ctx;

fail:
    log_error("Kernel boot failed.");
    kernel_cleanup_partial(ctx);
    free(ctx);
    return NULL;
}

void kernel_shutdown(KernelContext *ctx)
{
    if (!ctx) return;
    logger_log(LOG_INFO, "Spike shutting down...");
    atomic_store(&ctx->running, 0);
    if (ctx->scheduler) { scheduler_stop(ctx->scheduler); scheduler_shutdown(ctx->scheduler); ctx->scheduler=NULL; }
    if (ctx->dashboard) { dashboard_stop(ctx->dashboard); dashboard_shutdown(ctx->dashboard); ctx->dashboard=NULL; }
    if (ctx->deadlock_manager) { deadlock_shutdown(ctx->deadlock_manager); ctx->deadlock_manager=NULL; }
    if (ctx->sync_manager) { sync_shutdown(ctx->sync_manager); ctx->sync_manager=NULL; }
    if (ctx->ipc_manager) { ipc_shutdown(ctx->ipc_manager); ctx->ipc_manager=NULL; }
    if (ctx->process_table) { process_table_shutdown(ctx->process_table); ctx->process_table=NULL; }
    if (ctx->memory_manager) { memory_shutdown(ctx->memory_manager); ctx->memory_manager=NULL; }
    if (ctx->filesystem) { filesystem_shutdown(ctx->filesystem); ctx->filesystem=NULL; }
    if (ctx->disk) { disk_shutdown(ctx->disk); ctx->disk=NULL; }
    free(ctx);
    logger_log(LOG_INFO, "Spike shutdown complete.");
}
