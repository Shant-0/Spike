#include "command.h"
#include "config.h"
#include "dashboard.h"
#include "deadlock.h"
#include "disk.h"
#include "filesystem.h"
#include "ipc.h"
#include "memory.h"
#include "process.h"
#include "scheduler.h"
#include "sync.h"
#include "logger.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static time_t command_start_time = 0;

static void print_category(const char *title)
{
    printf("\n%s\n----------------------------------------\n", title);
}

static void cmd_help(void)
{
    printf("\n============================================================\n");
    printf("                    %s Shell Help\n", SPIKE_NAME);
    printf("============================================================\n");
    print_category("SYSTEM");
    printf("  help | clear | cls | about | version | dashboard\n");
    printf("  exit | quit\n");
    print_category("PROCESS MANAGEMENT");
    printf("  ps\n  create <name> <priority> <burst>\n  kill <pid>\n  suspend <pid>\n  resume <pid>\n");
    print_category("CPU SCHEDULING");
    printf("  schedule fcfs|rr|priority\n  schedule status\n  run\n");
    print_category("MEMORY MANAGEMENT");
    printf("  meminfo\n  memmap\n  malloc <bytes>\n  free <address>\n");
    print_category("FILE SYSTEM");
    printf("  ls [path]\n  pwd\n  cd <path>\n  mkdir <path>\n  rmdir <path>\n");
    printf("  touch <path>\n  cat <path>\n  write <path> <text>\n  rm <path>\n");
    print_category("IPC");
    printf("  queues\n  queue create <name>\n  queue destroy <id>\n");
    printf("  send <queue_id> <sender_pid> <receiver_pid> <message>\n");
    printf("  receive <queue_id>\n");
    print_category("SYNCHRONIZATION");
    printf("  mutex\n  mutex create <id> <name>\n  mutex lock <id> <pid>\n  mutex unlock <id> <pid>\n");
    printf("  semaphore | sem\n  semaphore create <id> <name> <initial>\n");
    printf("  semaphore wait <id>\n  semaphore signal <id>\n");
    print_category("DEADLOCK");
    printf("  deadlock\n  recover\n  resources\n");
    printf("\nCommands are case-insensitive. Quote arguments containing spaces.\n\n");
}

static void cmd_clear(void)
{
    printf("\033[2J\033[H");
    fflush(stdout);
}

static void cmd_about(void)
{
    printf("\n============================================\n");
    printf("          %s Operating System\n", SPIKE_NAME);
    printf("============================================\n");
    printf("Version           : %s\n", SPIKE_VERSION);
    printf("Type              : Operating System Simulator\n");
    printf("Language          : C\n");
    printf("Memory            : %d KB\n", TOTAL_MEMORY_KB);
    printf("Maximum Processes : %d\n", MAX_PROCESSES);
    printf("============================================\n\n");
}

static int parse_int_arg(const ParsedCommand *cmd, int index, int *value)
{
    if (!cmd || !value || index < 0 || index >= cmd->argc || !parse_int(cmd->argv[index], value)) {
        return 0;
    }
    return 1;
}

static int parse_size_arg(const ParsedCommand *cmd, int index, size_t *value)
{
    int parsed;
    if (!parse_int_arg(cmd, index, &parsed) || parsed < 0) return 0;
    *value = (size_t)parsed;
    return 1;
}


static void update_dashboard(KernelContext *ctx)
{
    if (!ctx || !ctx->dashboard) return;
    DashboardStats stats;
    memset(&stats, 0, sizeof(stats));
    stats.current_pid = ctx->scheduler ? scheduler_current_pid(ctx->scheduler) : -1;

    if (ctx->process_table) {
        pthread_mutex_lock(&ctx->process_table->lock);
        for (size_t i = 0; i < ctx->process_table->count; ++i) {
            ProcessState state = ctx->process_table->processes[i].state;
            stats.total_processes++;
            if (state == PROCESS_READY) stats.ready_processes++;
            else if (state == PROCESS_RUNNING) stats.running_processes++;
            else if (state == PROCESS_BLOCKED || state == PROCESS_WAITING) stats.blocked_processes++;
            else if (state == PROCESS_TERMINATED) stats.terminated_processes++;
        }
        pthread_mutex_unlock(&ctx->process_table->lock);
    }
    if (ctx->scheduler) {
        stats.total_ticks = scheduler_total_ticks(ctx->scheduler);
        unsigned long switches = scheduler_context_switches(ctx->scheduler);
        stats.cpu_utilization = stats.total_ticks ? (double)switches * 100.0 / (double)stats.total_ticks : 0.0;
        if (stats.cpu_utilization > 100.0) stats.cpu_utilization = 100.0;
    }
    if (ctx->memory_manager) {
        stats.total_memory = memory_total(ctx->memory_manager);
        stats.used_memory = memory_used(ctx->memory_manager);
        stats.free_memory = memory_free_space(ctx->memory_manager);
        stats.largest_free_block = memory_largest_free_block(ctx->memory_manager);
        stats.memory_fragmentation = memory_fragmentation(ctx->memory_manager);
    }
    if (ctx->disk) {
        stats.total_disk_blocks = disk_total_blocks(ctx->disk);
        stats.used_disk_blocks = disk_used_blocks(ctx->disk);
        stats.free_disk_blocks = disk_free_blocks(ctx->disk);
    }
    if (ctx->ipc_manager) {
        pthread_mutex_lock(&ctx->ipc_manager->lock);
        stats.active_ipc_queues = ctx->ipc_manager->queue_count;
        stats.total_ipc_messages = 0;
        for (size_t i = 0; i < IPC_MAX_QUEUES; ++i) {
            if (ctx->ipc_manager->queues[i].used) stats.total_ipc_messages += ctx->ipc_manager->queues[i].count;
        }
        pthread_mutex_unlock(&ctx->ipc_manager->lock);
    }
    if (ctx->sync_manager) {
        stats.active_semaphores = sync_get_semaphore_count(ctx->sync_manager);
        stats.active_mutexes = sync_get_mutex_count(ctx->sync_manager);
    }
    if (ctx->deadlock_manager) {
        stats.deadlock_detected = deadlock_exists(ctx->deadlock_manager);
    }
    if (command_start_time == 0) command_start_time = time(NULL);
    time_t now = time(NULL);
    if (now != (time_t)-1 && command_start_time != (time_t)-1 && now >= command_start_time)
        stats.uptime_seconds = (unsigned long long)(now - command_start_time);
    dashboard_update(ctx->dashboard, &stats);
}

static CommandResult cmd_process(KernelContext *ctx, const ParsedCommand *cmd)
{
    const char *name = cmd->argv[0];
    if (!ctx || !ctx->process_table) return CMD_ERROR;
    if (str_ieq(name, "ps")) {
        if (cmd->argc != 1) { printf("usage: ps\n"); return CMD_ERROR; }
        process_list(ctx->process_table); return CMD_CONTINUE;
    }
    if (str_ieq(name, "create")) {
        int priority, burst;
        if (cmd->argc != 4 || !parse_int_arg(cmd, 2, &priority) || !parse_int_arg(cmd, 3, &burst)) {
            printf("usage: create <name> <priority> <burst>\n"); return CMD_ERROR;
        }
        int pid = process_create(ctx->process_table, cmd->argv[1], priority, burst);
        if (pid < 0) { printf("spike: process creation failed.\n"); return CMD_ERROR; }
        printf("Process created successfully. PID=%d\n", pid); return CMD_CONTINUE;
    }
    int pid;
    if (cmd->argc != 2 || !parse_int_arg(cmd, 1, &pid)) {
        printf("usage: %s <pid>\n", name); return CMD_ERROR;
    }
    int result = str_ieq(name, "kill") ? process_kill(ctx->process_table, pid) :
                 str_ieq(name, "suspend") ? process_suspend(ctx->process_table, pid) :
                 process_resume(ctx->process_table, pid);
    if (result != 0) { printf("spike: process operation failed for PID %d.\n", pid); return CMD_ERROR; }
    printf("Process operation completed for PID %d.\n", pid);
    return CMD_CONTINUE;
}

static CommandResult cmd_scheduler(KernelContext *ctx, const ParsedCommand *cmd)
{
    if (!ctx || !ctx->scheduler) return CMD_ERROR;
    if (str_ieq(cmd->argv[0], "run")) {
        if (cmd->argc != 1) { printf("usage: run\n"); return CMD_ERROR; }
        int r = scheduler_run_once(ctx->scheduler);
        if (r < 0) { printf("spike: scheduler run failed.\n"); return CMD_ERROR; }
        if (r == 0) printf("No READY process is available.\n");
        return CMD_CONTINUE;
    }
    if (cmd->argc == 2 && str_ieq(cmd->argv[1], "status")) {
        scheduler_print_status(ctx->scheduler); return CMD_CONTINUE;
    }
    if (cmd->argc != 2) { printf("usage: schedule fcfs|rr|priority|status\n"); return CMD_ERROR; }
    SchedulerAlgorithm algorithm;
    if (str_ieq(cmd->argv[1], "fcfs")) algorithm = SCHEDULER_FCFS;
    else if (str_ieq(cmd->argv[1], "rr")) algorithm = SCHEDULER_ROUND_ROBIN;
    else if (str_ieq(cmd->argv[1], "priority")) algorithm = SCHEDULER_PRIORITY;
    else { printf("spike: unknown scheduling algorithm.\n"); return CMD_ERROR; }
    if (scheduler_set_algorithm(ctx->scheduler, algorithm) != 0) return CMD_ERROR;
    printf("Scheduling algorithm: %s\n", scheduler_algorithm_string(algorithm));
    return CMD_CONTINUE;
}

static CommandResult cmd_memory(KernelContext *ctx, const ParsedCommand *cmd)
{
    if (!ctx || !ctx->memory_manager) return CMD_ERROR;
    const char *name = cmd->argv[0];
    if (str_ieq(name, "meminfo")) { memory_print_info(ctx->memory_manager); return CMD_CONTINUE; }
    if (str_ieq(name, "memmap")) { memory_print_map(ctx->memory_manager); return CMD_CONTINUE; }
    if (str_ieq(name, "malloc")) {
        size_t size, address;
        if (cmd->argc != 2 || !parse_size_arg(cmd, 1, &size) || size == 0) { printf("usage: malloc <bytes>\n"); return CMD_ERROR; }
        MemoryResult r = memory_allocate_system(ctx->memory_manager, size, &address);
        if (r != MEMORY_OK) { printf("spike: malloc failed: %s.\n", memory_result_string(r)); return CMD_ERROR; }
        printf("Allocated %zu bytes at address %zu.\n", size, address); return CMD_CONTINUE;
    }
    if (cmd->argc != 2) { printf("usage: free <address>\n"); return CMD_ERROR; }
    size_t address;
    if (!parse_size_arg(cmd, 1, &address)) { printf("spike: invalid address.\n"); return CMD_ERROR; }
    MemoryResult r = memory_free_system(ctx->memory_manager, address);
    if (r != MEMORY_OK) { printf("spike: free failed: %s.\n", memory_result_string(r)); return CMD_ERROR; }
    printf("Memory block at %zu released.\n", address); return CMD_CONTINUE;
}

static CommandResult cmd_filesystem(KernelContext *ctx, const ParsedCommand *cmd)
{
    if (!ctx || !ctx->filesystem) return CMD_ERROR;
    const char *name = cmd->argv[0];
    int r = FS_OK;
    if (str_ieq(name, "ls") || str_ieq(name, "dir")) {
        if (cmd->argc > 2) { printf("usage: ls [path]\n"); return CMD_ERROR; }
        r = fs_ls(ctx->filesystem, cmd->argc == 2 ? cmd->argv[1] : NULL);
    } else if (str_ieq(name, "pwd")) {
        if (cmd->argc != 1) { printf("usage: pwd\n"); return CMD_ERROR; }
        r = fs_pwd(ctx->filesystem);
    } else if (str_ieq(name, "cd")) {
        if (cmd->argc != 2) { printf("usage: cd <path>\n"); return CMD_ERROR; }
        r = fs_cd(ctx->filesystem, cmd->argv[1]);
    } else if (str_ieq(name, "mkdir")) {
        if (cmd->argc != 2) { printf("usage: mkdir <path>\n"); return CMD_ERROR; }
        r = fs_mkdir(ctx->filesystem, cmd->argv[1]);
    } else if (str_ieq(name, "rmdir")) {
        if (cmd->argc != 2) { printf("usage: rmdir <path>\n"); return CMD_ERROR; }
        r = fs_rmdir(ctx->filesystem, cmd->argv[1]);
    } else if (str_ieq(name, "touch")) {
        if (cmd->argc != 2) { printf("usage: touch <path>\n"); return CMD_ERROR; }
        r = fs_touch(ctx->filesystem, cmd->argv[1]);
    } else if (str_ieq(name, "cat")) {
        char buffer[8192];
        if (cmd->argc != 2) { printf("usage: cat <path>\n"); return CMD_ERROR; }
        r = fs_read(ctx->filesystem, cmd->argv[1], buffer, sizeof(buffer));
        if (r == FS_OK) printf("%s\n", buffer);
    } else if (str_ieq(name, "write")) {
        if (cmd->argc != 3) { printf("usage: write <path> <text>\n"); return CMD_ERROR; }
        r = fs_write(ctx->filesystem, cmd->argv[1], cmd->argv[2]);
    } else if (str_ieq(name, "rm")) {
        if (cmd->argc != 2) { printf("usage: rm <path>\n"); return CMD_ERROR; }
        r = fs_rm(ctx->filesystem, cmd->argv[1]);
    }
    if (r != FS_OK) { printf("spike: filesystem operation failed: %s.\n", fs_result_string((FSResult)r)); return CMD_ERROR; }
    return CMD_CONTINUE;
}

static CommandResult cmd_ipc(KernelContext *ctx, const ParsedCommand *cmd)
{
    if (!ctx || !ctx->ipc_manager) return CMD_ERROR;
    const char *name = cmd->argv[0];
    if (str_ieq(name, "queues")) { ipc_print_status(ctx->ipc_manager); return CMD_CONTINUE; }
    if (str_ieq(name, "queue")) {
        if (cmd->argc == 3 && str_ieq(cmd->argv[1], "create")) {
            int id; IPCResult r = ipc_queue_create(ctx->ipc_manager, cmd->argv[2], &id);
            if (r != IPC_OK) { printf("spike: queue create failed: %s.\n", ipc_result_string(r)); return CMD_ERROR; }
            printf("Queue '%s' created with ID %d.\n", cmd->argv[2], id); return CMD_CONTINUE;
        }
        if (cmd->argc == 3 && str_ieq(cmd->argv[1], "destroy")) {
            int id; if (!parse_int_arg(cmd, 2, &id)) return CMD_ERROR;
            IPCResult r = ipc_queue_destroy(ctx->ipc_manager, id);
            if (r != IPC_OK) { printf("spike: queue destroy failed: %s.\n", ipc_result_string(r)); return CMD_ERROR; }
            return CMD_CONTINUE;
        }
        printf("usage: queue create <name> | queue destroy <id>\n"); return CMD_ERROR;
    }
    if (str_ieq(name, "send")) {
        int q, sender, receiver;
        if (cmd->argc != 5 || !parse_int_arg(cmd,1,&q) || !parse_int_arg(cmd,2,&sender) || !parse_int_arg(cmd,3,&receiver)) {
            printf("usage: send <queue_id> <sender_pid> <receiver_pid> <message>\n"); return CMD_ERROR;
        }
        IPCResult r = ipc_send_message(ctx->ipc_manager, q, sender, receiver, 0, cmd->argv[4]);
        if (r != IPC_OK) { printf("spike: send failed: %s.\n", ipc_result_string(r)); return CMD_ERROR; }
        return CMD_CONTINUE;
    }
    if (str_ieq(name, "receive")) {
        int q; IPCMessage msg;
        if (cmd->argc != 2 || !parse_int_arg(cmd,1,&q)) { printf("usage: receive <queue_id>\n"); return CMD_ERROR; }
        IPCResult r = ipc_try_receive(ctx->ipc_manager, q, &msg);
        if (r != IPC_OK) { printf("spike: receive failed: %s.\n", ipc_result_string(r)); return CMD_ERROR; }
        printf("Message from PID %d to PID %d: %s\n", msg.sender_pid, msg.receiver_pid, msg.data);
        return CMD_CONTINUE;
    }
    return CMD_ERROR;
}

static CommandResult cmd_sync(KernelContext *ctx, const ParsedCommand *cmd)
{
    if (!ctx || !ctx->sync_manager) return CMD_ERROR;
    const char *name = cmd->argv[0];
    if (str_ieq(name, "resources")) { sync_print_status(ctx->sync_manager); return CMD_CONTINUE; }
    if (str_ieq(name, "mutex")) {
        if (cmd->argc == 1) { sync_print_status(ctx->sync_manager); return CMD_CONTINUE; }
        if (cmd->argc == 4 && str_ieq(cmd->argv[1], "create")) {
            int id; if (!parse_int_arg(cmd,2,&id)) return CMD_ERROR;
            SyncResult r=sync_mutex_create(ctx->sync_manager,id,cmd->argv[3]);
            if(r!=SYNC_OK){printf("spike: %s.\n",sync_result_string(r));return CMD_ERROR;} return CMD_CONTINUE;
        }
        if (cmd->argc == 4 && (str_ieq(cmd->argv[1],"lock") || str_ieq(cmd->argv[1],"unlock"))) {
            int id,pid; if(!parse_int_arg(cmd,2,&id)||!parse_int_arg(cmd,3,&pid)) return CMD_ERROR;
            SyncResult r=str_ieq(cmd->argv[1],"lock")?sync_mutex_try_lock(ctx->sync_manager,id,pid):sync_mutex_unlock(ctx->sync_manager,id,pid);
            if(r!=SYNC_OK){printf("spike: %s.\n",sync_result_string(r));return CMD_ERROR;} return CMD_CONTINUE;
        }
    }
    if (str_ieq(name,"semaphore") || str_ieq(name,"sem")) {
        if(cmd->argc==1){sync_print_status(ctx->sync_manager);return CMD_CONTINUE;}
        if(cmd->argc==5 && str_ieq(cmd->argv[1],"create")){
            int id,value;if(!parse_int_arg(cmd,2,&id)||!parse_int_arg(cmd,4,&value))return CMD_ERROR;
            SyncResult r=sync_semaphore_create(ctx->sync_manager,id,cmd->argv[3],value);
            if(r!=SYNC_OK){printf("spike: %s.\n",sync_result_string(r));return CMD_ERROR;}return CMD_CONTINUE;
        }
        if(cmd->argc==3&&(str_ieq(cmd->argv[1],"wait")||str_ieq(cmd->argv[1],"signal"))){
            int id;if(!parse_int_arg(cmd,2,&id))return CMD_ERROR;
            SyncResult r=str_ieq(cmd->argv[1],"wait")?sync_semaphore_try_wait(ctx->sync_manager,id):sync_semaphore_signal(ctx->sync_manager,id);
            if(r!=SYNC_OK){printf("spike: %s.\n",sync_result_string(r));return CMD_ERROR;}return CMD_CONTINUE;
        }
    }
    printf("usage: mutex ... | semaphore ...\n"); return CMD_ERROR;
}

static CommandResult cmd_deadlock(KernelContext *ctx, const ParsedCommand *cmd)
{
    if (!ctx || !ctx->deadlock_manager) return CMD_ERROR;
    if (str_ieq(cmd->argv[0], "resources")) { deadlock_print_status(ctx->deadlock_manager); return CMD_CONTINUE; }
    if (str_ieq(cmd->argv[0], "deadlock")) {
        DeadlockReport report;
        DeadlockResult r=deadlock_detect(ctx->deadlock_manager,&report);
        if(r!=DEADLOCK_OK){printf("spike: deadlock detection failed.\n");return CMD_ERROR;}
        deadlock_print_report(&report); return CMD_CONTINUE;
    }
    if (str_ieq(cmd->argv[0], "recover")) {
        int victim=-1; int r=deadlock_detect_and_recover(ctx->deadlock_manager,&victim);
        if(r<0){printf("spike: deadlock recovery failed.\n");return CMD_ERROR;}
        if(r==0)printf("No deadlock detected.\n"); else printf("Deadlock recovered; victim PID=%d.\n",victim);
        return CMD_CONTINUE;
    }
    return CMD_ERROR;
}

CommandResult command_dispatch(KernelContext *ctx, const ParsedCommand *cmd)
{
    if (!cmd || cmd->argc <= 0 || !cmd->argv[0]) return CMD_CONTINUE;
    const char *name=cmd->argv[0];
    if (str_ieq(name,"help")){cmd_help();return CMD_CONTINUE;}
    if (str_ieq(name,"clear")||str_ieq(name,"cls")){cmd_clear();return CMD_CONTINUE;}
    if (str_ieq(name,"about")){cmd_about();return CMD_CONTINUE;}
    if (str_ieq(name,"version")){printf("%s version %s\n",SPIKE_NAME,SPIKE_VERSION);return CMD_CONTINUE;}
    if (str_ieq(name,"dashboard")){
        if(!ctx||!ctx->dashboard)return CMD_ERROR;
        update_dashboard(ctx);dashboard_render(ctx->dashboard);return CMD_CONTINUE;
    }
    if (str_ieq(name,"exit")||str_ieq(name,"quit"))return CMD_EXIT;
    if (str_ieq(name,"ps")||str_ieq(name,"create")||str_ieq(name,"kill")||str_ieq(name,"suspend")||str_ieq(name,"resume"))return cmd_process(ctx,cmd);
    if (str_ieq(name,"schedule")||str_ieq(name,"run"))return cmd_scheduler(ctx,cmd);
    if (str_ieq(name,"meminfo")||str_ieq(name,"memmap")||str_ieq(name,"malloc")||str_ieq(name,"free"))return cmd_memory(ctx,cmd);
    if (str_ieq(name,"ls")||str_ieq(name,"dir")||str_ieq(name,"pwd")||str_ieq(name,"cd")||str_ieq(name,"mkdir")||str_ieq(name,"rmdir")||str_ieq(name,"touch")||str_ieq(name,"cat")||str_ieq(name,"write")||str_ieq(name,"rm"))return cmd_filesystem(ctx,cmd);
    if (str_ieq(name,"queues")||str_ieq(name,"queue")||str_ieq(name,"send")||str_ieq(name,"receive"))return cmd_ipc(ctx,cmd);
    if (str_ieq(name,"mutex")||str_ieq(name,"semaphore")||str_ieq(name,"sem")||str_ieq(name,"resources"))return cmd_sync(ctx,cmd);
    if (str_ieq(name,"deadlock")||str_ieq(name,"recover"))return cmd_deadlock(ctx,cmd);
    printf("spike: unknown command '%s' (try 'help')\n",name);
    return CMD_ERROR;
}
