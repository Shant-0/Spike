/*
 * ============================================================
 * File    : memory.c
 * Project : Spike OS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Simulated memory manager.
 *
 * Allocation strategy:
 *
 *     FIRST FIT
 *
 * Features:
 *
 *     - fixed simulated memory
 *     - allocation
 *     - deallocation
 *     - block splitting
 *     - block merging
 *     - PID ownership
 *     - bounds checking
 *     - memory statistics
 *     - fragmentation calculation
 *     - thread safety
 * ============================================================
 */

#include "memory.h"
#include "logger.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/* ============================================================
 * Internal Helpers
 * ============================================================ */

/*
 * Recalculate used and free memory.
 *
 * Caller must hold manager->lock.
 */
static void update_memory_statistics(
    MemoryManager *manager)
{
    size_t used = 0;

    if (manager == NULL)
    {
        return;
    }

    for (size_t i = 0;
         i < manager->block_count;
         ++i)
    {
        if (manager->blocks[i].used)
        {
            used += manager->blocks[i].size;
        }
    }

    manager->used_memory = used;

    manager->free_memory =
        MAX_MEMORY - used;
}


/*
 * Find the block containing an exact starting address.
 *
 * Caller must hold manager->lock.
 */
static int find_block_index(
    MemoryManager *manager,
    size_t address)
{
    if (manager == NULL)
    {
        return -1;
    }

    for (size_t i = 0;
         i < manager->block_count;
         ++i)
    {
        if (manager->blocks[i].address == address)
        {
            return (int)i;
        }
    }

    return -1;
}


/*
 * Find a free block large enough for the request.
 *
 * FIRST FIT:
 *
 * The first suitable free block is selected.
 *
 * Caller must hold manager->lock.
 */
static int find_first_fit(
    MemoryManager *manager,
    size_t size)
{
    if (manager == NULL)
    {
        return -1;
    }

    for (size_t i = 0;
         i < manager->block_count;
         ++i)
    {
        if (!manager->blocks[i].used &&
            manager->blocks[i].size >= size)
        {
            return (int)i;
        }
    }

    return -1;
}


/*
 * Find a free metadata slot.
 *
 * Caller must hold manager->lock.
 */
static int find_free_metadata_slot(
    MemoryManager *manager)
{
    if (manager == NULL)
    {
        return -1;
    }

    for (size_t i = 0;
         i < MAX_MEMORY_BLOCKS;
         ++i)
    {
        /*
         * A block with size == 0 is considered an unused
         * metadata slot.
         */
        if (manager->blocks[i].size == 0)
        {
            return (int)i;
        }
    }

    return -1;
}


/*
 * Split a free block.
 *
 * Example:
 *
 *     Before:
 *
 *     [------------------------ FREE ------------------------]
 *
 *     Allocate 100 bytes:
 *
 *     [ALLOC 100][------------- FREE -------------------------]
 *
 * Caller must hold manager->lock.
 */
static int split_block(
    MemoryManager *manager,
    int block_index,
    size_t requested_size)
{
    MemoryBlock *block;
    int new_index;

    if (manager == NULL ||
        block_index < 0 ||
        (size_t)block_index >= manager->block_count)
    {
        return -1;
    }

    block =
        &manager->blocks[block_index];


    /*
     * No split required when the requested size consumes the
     * entire block.
     */
    if (block->size == requested_size)
    {
        return 0;
    }


    /*
     * Need metadata for the new free block.
     */
    new_index =
        find_free_metadata_slot(manager);

    if (new_index < 0)
    {
        return -1;
    }


    /*
     * Make sure we don't exceed the metadata array.
     */
    if ((size_t)new_index >= MAX_MEMORY_BLOCKS)
    {
        return -1;
    }


    /*
     * Move metadata into the new block.
     */
    MemoryBlock new_block;

    new_block.used = 0;

    new_block.address =
        block->address + requested_size;

    new_block.size =
        block->size - requested_size;

    new_block.owner_pid = -1;


    /*
     * Shrink original block.
     */
    block->size =
        requested_size;


    /*
     * Store new block.
     */
    manager->blocks[new_index] =
        new_block;


    /*
     * Increase metadata count if necessary.
     */
    if ((size_t)new_index >= manager->block_count)
    {
        manager->block_count =
            (size_t)new_index + 1;
    }


    return 0;
}


/*
 * Merge two adjacent free blocks.
 *
 * The lower-address block absorbs the higher-address block.
 *
 * Caller must hold manager->lock.
 */
static int merge_blocks(
    MemoryManager *manager,
    int first_index,
    int second_index)
{
    MemoryBlock *first;
    MemoryBlock *second;


    if (manager == NULL ||
        first_index < 0 ||
        second_index < 0 ||
        first_index == second_index)
    {
        return -1;
    }


    if ((size_t)first_index >= manager->block_count ||
        (size_t)second_index >= manager->block_count)
    {
        return -1;
    }


    first =
        &manager->blocks[first_index];

    second =
        &manager->blocks[second_index];


    if (first->used ||
        second->used)
    {
        return -1;
    }


    /*
     * Check adjacency.
     */
    if (first->address + first->size !=
        second->address)
    {
        return -1;
    }


    first->size += second->size;


    /*
     * Clear second metadata slot.
     */
    memset(
        second,
        0,
        sizeof(*second)
    );


    /*
     * Keep it explicitly free.
     */
    second->owner_pid = -1;


    return 0;
}


/*
 * Merge all adjacent free blocks.
 *
 * Caller must hold manager->lock.
 */
static void merge_all_free_blocks(
    MemoryManager *manager)
{
    int merged;


    if (manager == NULL)
    {
        return;
    }


    do
    {
        merged = 0;


        for (size_t i = 0;
             i < manager->block_count;
             ++i)
        {
            if (manager->blocks[i].size == 0 ||
                manager->blocks[i].used)
            {
                continue;
            }


            for (size_t j = 0;
                 j < manager->block_count;
                 ++j)
            {
                if (i == j ||
                    manager->blocks[j].size == 0 ||
                    manager->blocks[j].used)
                {
                    continue;
                }


                /*
                 * Determine which block has the lower address.
                 */
                int lower_index;
                int higher_index;


                if (manager->blocks[i].address <
                    manager->blocks[j].address)
                {
                    lower_index = (int)i;
                    higher_index = (int)j;
                }
                else
                {
                    lower_index = (int)j;
                    higher_index = (int)i;
                }


                if (manager->blocks[lower_index].address +
                    manager->blocks[lower_index].size ==
                    manager->blocks[higher_index].address)
                {
                    if (merge_blocks(
                            manager,
                            lower_index,
                            higher_index) == 0)
                    {
                        merged = 1;
                        break;
                    }
                }
            }


            if (merged)
            {
                break;
            }
        }

    } while (merged);
}


/*
 * Validate whether an address/size range lies inside a block.
 *
 * Caller must hold manager->lock.
 */
static int range_inside_block(
    const MemoryBlock *block,
    size_t address,
    size_t size)
{
    if (block == NULL ||
        !block->used)
    {
        return 0;
    }


    /*
     * Address must be within the block.
     */
    if (address < block->address)
    {
        return 0;
    }


    /*
     * Avoid unsigned integer overflow.
     */
    if (address - block->address >
        block->size)
    {
        return 0;
    }


    if (size >
        block->size -
        (address - block->address))
    {
        return 0;
    }


    return 1;
}


/*
 * Create a short log message without requiring a formatted
 * logger API.
 */
static void log_memory_message(
    const char *action,
    int pid,
    size_t address,
    size_t size)
{
    char message[256];

    if (action == NULL)
    {
        return;
    }


    if (pid >= 0)
    {
        snprintf(
            message,
            sizeof(message),
            "%s: PID=%d address=%zu size=%zu.",
            action,
            pid,
            address,
            size
        );
    }
    else
    {
        snprintf(
            message,
            sizeof(message),
            "%s: address=%zu size=%zu.",
            action,
            address,
            size
        );
    }


    log_info(message);
}


/* ============================================================
 * Initialization
 * ============================================================ */

MemoryManager *memory_init(void)
{
    MemoryManager *manager;


    manager =
        calloc(
            1,
            sizeof(*manager)
        );


    if (manager == NULL)
    {
        log_error(
            "Failed to allocate memory manager."
        );

        return NULL;
    }


    /*
     * Initialize mutex.
     */
    if (pthread_mutex_init(
            &manager->lock,
            NULL) != 0)
    {
        log_error(
            "Failed to initialize memory-manager mutex."
        );

        free(manager);

        return NULL;
    }


    /*
     * The entire simulated memory starts as one free block.
     */
    manager->block_count = 1;

    manager->used_memory = 0;

    manager->free_memory =
        MAX_MEMORY;


    manager->blocks[0].used = 0;

    manager->blocks[0].address = 0;

    manager->blocks[0].size =
        MAX_MEMORY;

    manager->blocks[0].owner_pid = -1;


    log_info(
        "Simulated memory initialized."
    );


    return manager;
}


/* ============================================================
 * Shutdown
 * ============================================================ */

void memory_shutdown(
    MemoryManager *manager)
{
    if (manager == NULL)
    {
        return;
    }


    log_info(
        "Simulated memory manager shutting down."
    );


    pthread_mutex_destroy(
        &manager->lock
    );


    free(manager);
}


/* ============================================================
 * Allocation
 * ============================================================ */

MemoryResult memory_allocate(
    MemoryManager *manager,
    int pid,
    size_t size,
    size_t *address_out)
{
    int block_index;
    MemoryBlock *block;
    size_t address;


    if (manager == NULL ||
        address_out == NULL ||
        pid <= 0 ||
        size == 0)
    {
        return MEMORY_INVALID_ARGUMENT;
    }


    if (size > MAX_MEMORY)
    {
        return MEMORY_TOO_LARGE;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    /*
     * Find first suitable free block.
     */
    block_index =
        find_first_fit(
            manager,
            size
        );


    if (block_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_OUT_OF_MEMORY;
    }


    block =
        &manager->blocks[block_index];


    address =
        block->address;


    /*
     * Split if necessary.
     */
    if (block->size > size)
    {
        if (split_block(
                manager,
                block_index,
                size) != 0)
        {
            pthread_mutex_unlock(
                &manager->lock
            );

            return MEMORY_NO_BLOCK;
        }
    }


    /*
     * Mark the selected block as allocated.
     */
    block->used = 1;

    block->owner_pid = pid;


    update_memory_statistics(
        manager
    );


    *address_out = address;


    pthread_mutex_unlock(
        &manager->lock
    );


    log_memory_message(
        "Memory allocated",
        pid,
        address,
        size
    );


    return MEMORY_OK;
}


/* ============================================================
 * System Allocation
 * ============================================================ */

MemoryResult memory_allocate_system(
    MemoryManager *manager,
    size_t size,
    size_t *address_out)
{
    int block_index;
    MemoryBlock *block;
    size_t address;


    if (manager == NULL ||
        address_out == NULL ||
        size == 0)
    {
        return MEMORY_INVALID_ARGUMENT;
    }


    if (size > MAX_MEMORY)
    {
        return MEMORY_TOO_LARGE;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    block_index =
        find_first_fit(
            manager,
            size
        );


    if (block_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_OUT_OF_MEMORY;
    }


    block =
        &manager->blocks[block_index];


    address =
        block->address;


    if (block->size > size)
    {
        if (split_block(
                manager,
                block_index,
                size) != 0)
        {
            pthread_mutex_unlock(
                &manager->lock
            );

            return MEMORY_NO_BLOCK;
        }
    }


    block->used = 1;

    block->owner_pid = -1;


    update_memory_statistics(
        manager
    );


    *address_out = address;


    pthread_mutex_unlock(
        &manager->lock
    );


    log_memory_message(
        "System memory allocated",
        -1,
        address,
        size
    );


    return MEMORY_OK;
}


/* ============================================================
 * Free
 * ============================================================ */

MemoryResult memory_free(
    MemoryManager *manager,
    int pid,
    size_t address)
{
    int block_index;
    MemoryBlock *block;
    size_t size;


    if (manager == NULL ||
        pid <= 0)
    {
        return MEMORY_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    block_index =
        find_block_index(
            manager,
            address
        );


    if (block_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_INVALID_ADDRESS;
    }


    block =
        &manager->blocks[block_index];


    /*
     * Already free.
     */
    if (!block->used)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_DOUBLE_FREE;
    }


    /*
     * Ownership check.
     */
    if (block->owner_pid != pid)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_NOT_OWNER;
    }


    size =
        block->size;


    /*
     * Release block.
     */
    block->used = 0;

    block->owner_pid = -1;


    /*
     * Merge neighboring free blocks.
     */
    merge_all_free_blocks(
        manager
    );


    update_memory_statistics(
        manager
    );


    pthread_mutex_unlock(
        &manager->lock
    );


    log_memory_message(
        "Memory freed",
        pid,
        address,
        size
    );


    return MEMORY_OK;
}


/* ============================================================
 * Free System Allocation
 * ============================================================ */

MemoryResult memory_free_system(
    MemoryManager *manager,
    size_t address)
{
    int block_index;
    MemoryBlock *block;
    size_t size;


    if (manager == NULL)
    {
        return MEMORY_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    block_index =
        find_block_index(
            manager,
            address
        );


    if (block_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_INVALID_ADDRESS;
    }


    block =
        &manager->blocks[block_index];


    if (!block->used)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_DOUBLE_FREE;
    }


    /*
     * System allocations have owner_pid == -1.
     */
    if (block->owner_pid != -1)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_NOT_OWNER;
    }


    size =
        block->size;


    block->used = 0;

    block->owner_pid = -1;


    merge_all_free_blocks(
        manager
    );


    update_memory_statistics(
        manager
    );


    pthread_mutex_unlock(
        &manager->lock
    );


    log_memory_message(
        "System memory freed",
        -1,
        address,
        size
    );


    return MEMORY_OK;
}


/* ============================================================
 * Free All Process Memory
 * ============================================================ */

int memory_free_process(
    MemoryManager *manager,
    int pid)
{
    int released = 0;


    if (manager == NULL ||
        pid <= 0)
    {
        return -1;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    for (size_t i = 0;
         i < manager->block_count;
         ++i)
    {
        MemoryBlock *block =
            &manager->blocks[i];


        if (block->used &&
            block->owner_pid == pid)
        {
            block->used = 0;
            block->owner_pid = -1;

            released++;
        }
    }


    if (released > 0)
    {
        merge_all_free_blocks(
            manager
        );
    }


    update_memory_statistics(
        manager
    );


    pthread_mutex_unlock(
        &manager->lock
    );


    if (released > 0)
    {
        char message[128];

        snprintf(
            message,
            sizeof(message),
            "Released %d memory block(s) belonging to PID=%d.",
            released,
            pid
        );

        log_info(message);
    }


    return released;
}


/* ============================================================
 * Memory Write
 * ============================================================ */

MemoryResult memory_write(
    MemoryManager *manager,
    int pid,
    size_t address,
    const void *data,
    size_t size)
{
    int block_index;
    MemoryBlock *block;


    if (manager == NULL ||
        data == NULL ||
        size == 0 ||
        pid <= 0)
    {
        return MEMORY_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    block_index =
        find_block_index(
            manager,
            address
        );


    if (block_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_INVALID_ADDRESS;
    }


    block =
        &manager->blocks[block_index];


    if (!block->used)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_INVALID_ADDRESS;
    }


    if (block->owner_pid != pid)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_NOT_OWNER;
    }


    if (!range_inside_block(
            block,
            address,
            size))
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_INVALID_ADDRESS;
    }


    memcpy(
        manager->memory + address,
        data,
        size
    );


    pthread_mutex_unlock(
        &manager->lock
    );


    return MEMORY_OK;
}


/* ============================================================
 * Memory Read
 * ============================================================ */

MemoryResult memory_read(
    MemoryManager *manager,
    int pid,
    size_t address,
    void *buffer,
    size_t size)
{
    int block_index;
    MemoryBlock *block;


    if (manager == NULL ||
        buffer == NULL ||
        size == 0 ||
        pid <= 0)
    {
        return MEMORY_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    block_index =
        find_block_index(
            manager,
            address
        );


    if (block_index < 0)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_INVALID_ADDRESS;
    }


    block =
        &manager->blocks[block_index];


    if (!block->used)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_INVALID_ADDRESS;
    }


    if (block->owner_pid != pid)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_NOT_OWNER;
    }


    if (!range_inside_block(
            block,
            address,
            size))
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return MEMORY_INVALID_ADDRESS;
    }


    memcpy(
        buffer,
        manager->memory + address,
        size
    );


    pthread_mutex_unlock(
        &manager->lock
    );


    return MEMORY_OK;
}


/* ============================================================
 * Memory Statistics
 * ============================================================ */

size_t memory_total(
    MemoryManager *manager)
{
    return manager != NULL
        ? MAX_MEMORY
        : 0;
}


size_t memory_used(
    MemoryManager *manager)
{
    size_t used;


    if (manager == NULL)
    {
        return 0;
    }


    pthread_mutex_lock(
        &manager->lock
    );

    used =
        manager->used_memory;

    pthread_mutex_unlock(
        &manager->lock
    );


    return used;
}


size_t memory_free_space(
    MemoryManager *manager)
{
    size_t free_space;


    if (manager == NULL)
    {
        return 0;
    }


    pthread_mutex_lock(
        &manager->lock
    );

    free_space =
        manager->free_memory;

    pthread_mutex_unlock(
        &manager->lock
    );


    return free_space;
}


/* ============================================================
 * Largest Free Block
 * ============================================================ */

size_t memory_largest_free_block(
    MemoryManager *manager)
{
    size_t largest = 0;


    if (manager == NULL)
    {
        return 0;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    for (size_t i = 0;
         i < manager->block_count;
         ++i)
    {
        MemoryBlock *block =
            &manager->blocks[i];


        if (!block->used &&
            block->size > largest)
        {
            largest =
                block->size;
        }
    }


    pthread_mutex_unlock(
        &manager->lock
    );


    return largest;
}


/* ============================================================
 * Fragmentation
 * ============================================================ */

double memory_fragmentation(
    MemoryManager *manager)
{
    size_t largest;
    size_t free_space;


    if (manager == NULL)
    {
        return 0.0;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    free_space =
        manager->free_memory;


    largest = 0;


    for (size_t i = 0;
         i < manager->block_count;
         ++i)
    {
        MemoryBlock *block =
            &manager->blocks[i];


        if (!block->used &&
            block->size > largest)
        {
            largest =
                block->size;
        }
    }


    pthread_mutex_unlock(
        &manager->lock
    );


    /*
     * Fragmentation formula:
     *
     *     1 - largest_free_block / total_free_memory
     *
     * Example:
     *
     *     total free = 100
     *     largest    = 100
     *
     *     fragmentation = 0%
     */
    if (free_space == 0)
    {
        return 0.0;
    }


    return
        (1.0 -
         ((double)largest /
          (double)free_space))
        * 100.0;
}


/* ============================================================
 * Memory Map
 * ============================================================ */

void memory_print_map(
    MemoryManager *manager)
{
    if (manager == NULL)
    {
        printf(
            "Memory manager unavailable.\n"
        );

        return;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    printf("\n");
    printf(
        "============================================================\n"
    );

    printf(
        "                    MEMORY MAP\n"
    );

    printf(
        "============================================================\n"
    );


    printf(
        "%-10s %-10s %-10s %-10s\n",
        "ADDRESS",
        "SIZE",
        "STATUS",
        "PID"
    );


    printf(
        "------------------------------------------------------------\n"
    );


    /*
     * Print blocks sorted by address.
     *
     * The metadata array isn't necessarily ordered because
     * blocks can be split and merged.
     */
    for (size_t address = 0;
         address < MAX_MEMORY;)
    {
        int found = 0;


        for (size_t i = 0;
             i < manager->block_count;
             ++i)
        {
            MemoryBlock *block =
                &manager->blocks[i];


            if (block->size == 0 ||
                block->address != address)
            {
                continue;
            }


            printf(
                "%-10zu %-10zu %-10s ",
                block->address,
                block->size,
                block->used
                    ? "USED"
                    : "FREE"
            );


            if (block->used)
            {
                printf(
                    "%-10d",
                    block->owner_pid
                );
            }
            else
            {
                printf(
                    "%-10s",
                    "-"
                );
            }


            printf("\n");


            address += block->size;

            found = 1;

            break;
        }


        /*
         * Defensive protection against malformed metadata.
         */
        if (!found)
        {
            break;
        }
    }


    printf(
        "------------------------------------------------------------\n"
    );


    printf(
        "Total: %zu bytes | Used: %zu bytes | Free: %zu bytes\n",
        (size_t)MAX_MEMORY,
        manager->used_memory,
        manager->free_memory
    );


    /*
     * Calculate fragmentation directly while manager->lock is
     * already held.
     *
     * Do NOT call memory_fragmentation(manager) here because
     * memory_fragmentation() acquires manager->lock itself.
     * Calling it while this mutex is already locked would cause
     * a self-deadlock on the non-recursive pthread mutex.
     */
    {
        size_t largest_free = 0;
        double fragmentation = 0.0;

        for (size_t i = 0;
             i < manager->block_count;
             ++i)
        {
            MemoryBlock *block =
                &manager->blocks[i];

            if (!block->used &&
                block->size > largest_free)
            {
                largest_free =
                    block->size;
            }
        }

        if (manager->free_memory > 0)
        {
            fragmentation =
                (1.0 -
                 ((double)largest_free /
                  (double)manager->free_memory))
                * 100.0;
        }

        printf(
            "Fragmentation: %.2f%%\n",
            fragmentation
        );
    }


    printf(
        "============================================================\n"
    );


    pthread_mutex_unlock(
        &manager->lock
    );
}


/* ============================================================
 * Memory Information
 * ============================================================ */

void memory_print_info(
    MemoryManager *manager)
{
    size_t total;
    size_t used;
    size_t free_space;
    size_t largest;
    double fragmentation;


    if (manager == NULL)
    {
        printf(
            "Memory manager unavailable.\n"
        );

        return;
    }


    total =
        memory_total(manager);

    used =
        memory_used(manager);

    free_space =
        memory_free_space(manager);

    largest =
        memory_largest_free_block(manager);

    fragmentation =
        memory_fragmentation(manager);


    printf("\n");
    printf(
        "============================================\n"
    );

    printf(
        "             MEMORY INFORMATION             \n"
    );

    printf(
        "============================================\n"
    );


    printf(
        "Total memory        : %zu bytes\n",
        total
    );

    printf(
        "Used memory         : %zu bytes\n",
        used
    );

    printf(
        "Free memory         : %zu bytes\n",
        free_space
    );

    printf(
        "Largest free block  : %zu bytes\n",
        largest
    );

    printf(
        "Fragmentation       : %.2f%%\n",
        fragmentation
    );


    printf(
        "============================================\n"
    );

    printf("\n");
}


/* ============================================================
 * Result String
 * ============================================================ */

const char *memory_result_string(
    MemoryResult result)
{
    switch (result)
    {
        case MEMORY_OK:
            return "success";

        case MEMORY_ERROR:
            return "memory manager error";

        case MEMORY_INVALID_ARGUMENT:
            return "invalid argument";

        case MEMORY_OUT_OF_MEMORY:
            return "not enough contiguous memory";

        case MEMORY_INVALID_ADDRESS:
            return "invalid memory address";

        case MEMORY_DOUBLE_FREE:
            return "memory block already free";

        case MEMORY_NOT_OWNER:
            return "process does not own this memory block";

        case MEMORY_TOO_LARGE:
            return "requested memory is too large";

        case MEMORY_NO_BLOCK:
            return "no metadata block available";

        default:
            return "unknown memory error";
    }
}


/* ============================================================
 * Block Size
 * ============================================================ */

size_t memory_block_size(
    MemoryManager *manager,
    size_t address)
{
    int index;
    size_t size;


    if (manager == NULL)
    {
        return 0;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    index =
        find_block_index(
            manager,
            address
        );


    if (index < 0 ||
        !manager->blocks[index].used)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return 0;
    }


    size =
        manager->blocks[index].size;


    pthread_mutex_unlock(
        &manager->lock
    );


    return size;
}