/*
 * ============================================================
 * File    : disk.h
 * Project : Spike OS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Simulated disk subsystem.
 *
 * The disk is represented as a fixed number of blocks.
 * Each block contains DISK_BLOCK_SIZE bytes.
 *
 * This module provides:
 *
 *     - disk initialization
 *     - block read
 *     - block write
 *     - block clear
 *     - disk formatting
 *     - block allocation
 *     - block release
 *     - disk statistics
 *     - thread safety
 *
 * This is a simulated disk, not the host operating system's
 * actual disk.
 * ============================================================
 */

#ifndef SPIKE_DISK_H
#define SPIKE_DISK_H

#include <stddef.h>
#include <pthread.h>

#include "config.h"


/* ============================================================
 * Disk Configuration
 * ============================================================ */

#define DISK_BLOCK_SIZE         64
#define DISK_BLOCK_COUNT        256
#define DISK_TOTAL_SIZE         \
    (DISK_BLOCK_SIZE * DISK_BLOCK_COUNT)


/* ============================================================
 * Disk Result Codes
 * ============================================================ */

typedef enum
{
    DISK_OK = 0,

    DISK_ERROR = -1,
    DISK_INVALID_ARGUMENT = -2,
    DISK_INVALID_BLOCK = -3,
    DISK_BLOCK_IN_USE = -4,
    DISK_NO_FREE_BLOCK = -5,
    DISK_NOT_ALLOCATED = -6,
    DISK_IO_ERROR = -7

} DiskResult;


/* ============================================================
 * Disk
 * ============================================================ */

typedef struct Disk
{
    /*
     * Simulated disk data.
     */
    unsigned char data[DISK_TOTAL_SIZE];

    /*
     * Allocation bitmap.
     *
     * 0 = free
     * 1 = allocated
     */
    unsigned char allocation_map[DISK_BLOCK_COUNT];

    /*
     * Number of allocated blocks.
     */
    size_t used_blocks;

    /*
     * Protects disk operations.
     */
    pthread_mutex_t lock;

} Disk;


/* ============================================================
 * Initialization
 * ============================================================ */

/*
 * Create and initialize a simulated disk.
 */
Disk *disk_init(void);


/*
 * Destroy the disk.
 *
 * Passing NULL is safe.
 */
void disk_shutdown(Disk *disk);


/*
 * Format the entire simulated disk.
 *
 * All blocks become free and all data is cleared.
 */
DiskResult disk_format(Disk *disk);


/* ============================================================
 * Block Allocation
 * ============================================================ */

/*
 * Allocate one free disk block.
 *
 * The selected block number is returned through block_out.
 */
DiskResult disk_allocate_block(
    Disk *disk,
    int *block_out
);


/*
 * Release an allocated block.
 */
DiskResult disk_free_block(
    Disk *disk,
    int block_number
);


/*
 * Check whether a block is allocated.
 *
 * Returns:
 *
 *     1 = allocated
 *     0 = free / invalid
 */
int disk_block_used(
    Disk *disk,
    int block_number
);


/* ============================================================
 * Block I/O
 * ============================================================ */

/*
 * Read one complete block.
 *
 * buffer must contain at least DISK_BLOCK_SIZE bytes.
 */
DiskResult disk_read_block(
    Disk *disk,
    int block_number,
    void *buffer
);


/*
 * Write one complete block.
 *
 * buffer must contain at least DISK_BLOCK_SIZE bytes.
 */
DiskResult disk_write_block(
    Disk *disk,
    int block_number,
    const void *buffer
);


/*
 * Clear one block.
 */
DiskResult disk_clear_block(
    Disk *disk,
    int block_number
);


/* ============================================================
 * Information
 * ============================================================ */

size_t disk_total_blocks(
    Disk *disk
);

size_t disk_used_blocks(
    Disk *disk
);

size_t disk_free_blocks(
    Disk *disk
);

size_t disk_total_bytes(
    Disk *disk
);

size_t disk_used_bytes(
    Disk *disk
);

size_t disk_free_bytes(
    Disk *disk
);


/*
 * Print disk information.
 */
void disk_print_info(
    Disk *disk
);


/*
 * Print allocation map.
 */
void disk_print_map(
    Disk *disk
);


/*
 * Convert result code to readable text.
 */
const char *disk_result_string(
    DiskResult result
);

#endif /* SPIKE_DISK_H */