#ifndef SPIKE_CONFIG_H
#define SPIKE_CONFIG_H

/*
 * ============================================================
 * Spike OS Simulator - Global Configuration
 * ============================================================
 *
 * Central configuration values shared by the simulator.
 *
 * Keep subsystem-specific constants in their own modules when
 * possible. Values here should represent global system limits
 * and configuration.
 */

/* ============================================================
 * System Identity
 * ============================================================ */

#define SPIKE_NAME              "Spike"
#define SPIKE_VERSION           "0.1.0"


/* ============================================================
 * Process Limits
 * ============================================================ */

#define MAX_PROCESSES           64
#define MAX_OPEN_FILES          32


/* ============================================================
 * Path and Filename Limits
 * ============================================================ */

#define MAX_PATH_LEN            256
#define MAX_FILENAME_LEN        64


/* ============================================================
 * Shell Limits
 * ============================================================ */

#define MAX_CMD_LEN             512
#define MAX_CMD_ARGS            16


/* ============================================================
 * Logger
 * ============================================================ */

#define MAX_LOG_LINE            512
#define MAX_MESSAGE_LENGTH      256
#define MAX_MESSAGES            100
#define MAX_SEMAPHORES          32
#define MAX_MUTEXES             32


/* ============================================================
 * Simulated Memory
 * ============================================================ */

#define TOTAL_MEMORY_KB         4096
#define MAX_MEMORY              (TOTAL_MEMORY_KB * 1024)
#define PAGE_SIZE_KB            4


/* ============================================================
 * Scheduler
 * ============================================================ */

#define TIME_QUANTUM_MS         100
#define SCHEDULER_TICK_MS       50


/* ============================================================
 * Deadlock Detection
 * ============================================================ */

#define DEADLOCK_CHECK_INTERVAL_MS  1000


/* ============================================================
 * Persistent Data Paths
 * ============================================================ */

#define DATA_DIR                "data/"

#define LOG_FILE_PATH           DATA_DIR "system.log"
#define FILESYSTEM_DAT_PATH     DATA_DIR "filesystem.dat"
#define PROCESS_DAT_PATH        DATA_DIR "process.dat"
#define MEMORY_DAT_PATH         DATA_DIR "memory.dat"
#define CONFIG_DAT_PATH         DATA_DIR "config.dat"

#endif /* SPIKE_CONFIG_H */