/*
 * ============================================================
 * File    : memory.h
 * Project : Spike OS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Simulated memory management subsystem.
 *
 * The simulator maintains a fixed-size memory region defined
 * by MAX_MEMORY in config.h.
 *
 * Supported operations:
 *
 *     - allocation
 *     - deallocation
 *     - first-fit allocation
 *     - block splitting
 *     - adjacent block merging
 *     - PID ownership
 *     - memory statistics
 *     - memory map display
 *
 * This is NOT real operating-system memory management.
 * It is a simulation of dynamic memory allocation for the
 * educational OS project.
 * ============================================================
 */

#ifndef SPIKE_MEMORY_H
#define SPIKE_MEMORY_H

#include <stddef.h>
#include <pthread.h>

#include "config.h"


/* ============================================================
 * Memory Constants
 * ============================================================ */

/*
 * Maximum number of memory blocks.
 *
 * A single allocation may split a free block into:
 *
 *     allocated block + free block
 *
 * Therefore we keep a block table larger than MAX_PROCESSES.
 */
#define MAX_MEMORY_BLOCKS       (MAX_PROCESSES * 2 + 10)


/* ============================================================
 * Memory Result Codes
 * ============================================================ */

typedef enum
{
    MEMORY_OK = 0,

    MEMORY_ERROR = -1,
    MEMORY_INVALID_ARGUMENT = -2,
    MEMORY_OUT_OF_MEMORY = -3,
    MEMORY_INVALID_ADDRESS = -4,
    MEMORY_DOUBLE_FREE = -5,
    MEMORY_NOT_OWNER = -6,
    MEMORY_TOO_LARGE = -7,
    MEMORY_NO_BLOCK = -8

} MemoryResult;


/* ============================================================
 * Memory Block
 * ============================================================ */

typedef struct MemoryBlock
{
    /*
     * Whether this block is currently in use.
     *
     * 0 = free
     * 1 = allocated
     */
    int used;

    /*
     * Simulated memory address.
     *
     * This is an offset inside the simulated memory array.
     *
     * Example:
     *
     *     address = 0
     *     address = 256
     *     address = 1024
     */
    size_t address;

    /*
     * Size of this block in bytes.
     */
    size_t size;

    /*
     * PID owning the block.
     *
     * -1 means the block is free.
     */
    int owner_pid;

} MemoryBlock;


/* ============================================================
 * Memory Manager
 * ============================================================ */

typedef struct MemoryManager
{
    /*
     * Simulated physical memory.
     *
     * No actual OS memory is being managed here.
     */
    unsigned char memory[MAX_MEMORY];

    /*
     * Block metadata.
     */
    MemoryBlock blocks[MAX_MEMORY_BLOCKS];

    /*
     * Number of active block records.
     */
    size_t block_count;

    /*
     * Number of allocated bytes.
     */
    size_t used_memory;

    /*
     * Number of free bytes.
     */
    size_t free_memory;

    /*
     * Protects the memory manager.
     *
     * Required because scheduler/process threads may access
     * memory concurrently.
     */
    pthread_mutex_t lock;

} MemoryManager;


/* ============================================================
 * Initialization / Shutdown
 * ============================================================ */

/*
 * Initialize the simulated memory manager.
 *
 * Returns:
 *
 *     MemoryManager* on success
 *     NULL on failure
 */
MemoryManager *memory_init(void);


/*
 * Destroy the memory manager.
 *
 * Passing NULL is safe.
 */
void memory_shutdown(MemoryManager *manager);


/* ============================================================
 * Allocation
 * ============================================================ */

/*
 * Allocate simulated memory for a process.
 *
 * Uses the First-Fit allocation strategy.
 *
 * Parameters:
 *
 *     manager     Memory manager
 *     pid         Owner process ID
 *     size        Number of bytes requested
 *     address_out Receives simulated address
 *
 * Returns:
 *
 *      MEMORY_OK
 *      MEMORY_INVALID_ARGUMENT
 *      MEMORY_OUT_OF_MEMORY
 *      MEMORY_TOO_LARGE
 *      MEMORY_NO_BLOCK
 */
MemoryResult memory_allocate(
    MemoryManager *manager,
    int pid,
    size_t size,
    size_t *address_out
);


/*
 * Allocate simulated memory without assigning a process owner.
 *
 * Useful for kernel/system allocations.
 *
 * owner_pid will be -1.
 */
MemoryResult memory_allocate_system(
    MemoryManager *manager,
    size_t size,
    size_t *address_out
);


/* ============================================================
 * Deallocation
 * ============================================================ */

/*
 * Free a block owned by a process.
 */
MemoryResult memory_free(
    MemoryManager *manager,
    int pid,
    size_t address
);


/*
 * Free a system/kernel allocation.
 *
 * Only blocks with owner_pid == -1 can be released through this
 * function.
 */
MemoryResult memory_free_system(
    MemoryManager *manager,
    size_t address
);


/*
 * Release every memory block belonging to a process.
 *
 * Useful when a process is terminated.
 *
 * Returns the number of blocks released.
 */
int memory_free_process(
    MemoryManager *manager,
    int pid
);


/* ============================================================
 * Memory Access
 * ============================================================ */

/*
 * Write data into an allocated memory block.
 *
 * The operation is bounds checked.
 */
MemoryResult memory_write(
    MemoryManager *manager,
    int pid,
    size_t address,
    const void *data,
    size_t size
);


/*
 * Read data from an allocated memory block.
 *
 * The operation is bounds checked.
 */
MemoryResult memory_read(
    MemoryManager *manager,
    int pid,
    size_t address,
    void *buffer,
    size_t size
);


/* ============================================================
 * Information
 * ============================================================ */

/*
 * Return total simulated memory.
 */
size_t memory_total(
    MemoryManager *manager
);


/*
 * Return currently used memory.
 */
size_t memory_used(
    MemoryManager *manager
);


/*
 * Return currently free memory.
 */
size_t memory_free_space(
    MemoryManager *manager
);


/*
 * Return the size of the largest contiguous free block.
 */
size_t memory_largest_free_block(
    MemoryManager *manager
);


/*
 * Return fragmentation percentage.
 *
 * Result is between 0.0 and 100.0.
 */
double memory_fragmentation(
    MemoryManager *manager
);


/*
 * Print a visual memory map.
 */
void memory_print_map(
    MemoryManager *manager
);


/*
 * Print memory statistics.
 */
void memory_print_info(
    MemoryManager *manager
);


/*
 * Convert a MemoryResult to a readable string.
 */
const char *memory_result_string(
    MemoryResult result
);


/*
 * Find the size of a block at a given address.
 *
 * Returns:
 *
 *     block size on success
 *     0 if address is invalid
 */
size_t memory_block_size(
    MemoryManager *manager,
    size_t address
);

#endif /* SPIKE_MEMORY_H */