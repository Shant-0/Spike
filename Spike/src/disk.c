/*
 * ============================================================
 * File    : disk.c
 * Project : Spike OS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Implementation of the simulated disk subsystem.
 * ============================================================
 */

#include "disk.h"
#include "logger.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/* ============================================================
 * Internal Helper
 * ============================================================ */

static int valid_block(int block_number)
{
    return block_number >= 0 &&
           block_number < DISK_BLOCK_COUNT;
}


/* ============================================================
 * Initialization
 * ============================================================ */

Disk *disk_init(void)
{
    Disk *disk;


    disk = calloc(1, sizeof(*disk));

    if (disk == NULL)
    {
        log_error(
            "Failed to allocate simulated disk."
        );

        return NULL;
    }


    if (pthread_mutex_init(
            &disk->lock,
            NULL) != 0)
    {
        log_error(
            "Failed to initialize disk mutex."
        );

        free(disk);

        return NULL;
    }


    /*
     * calloc() already gives us:
     *
     *     zeroed disk data
     *     zeroed allocation map
     *
     * Therefore every block starts free.
     */
    disk->used_blocks = 0;


    log_info(
        "Simulated disk initialized."
    );


    return disk;
}


/* ============================================================
 * Shutdown
 * ============================================================ */

void disk_shutdown(Disk *disk)
{
    if (disk == NULL)
    {
        return;
    }


    log_info(
        "Simulated disk shutting down."
    );


    pthread_mutex_destroy(
        &disk->lock
    );


    free(disk);
}


/* ============================================================
 * Format
 * ============================================================ */

DiskResult disk_format(Disk *disk)
{
    if (disk == NULL)
    {
        return DISK_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(
        &disk->lock
    );


    memset(
        disk->data,
        0,
        sizeof(disk->data)
    );


    memset(
        disk->allocation_map,
        0,
        sizeof(disk->allocation_map)
    );


    disk->used_blocks = 0;


    pthread_mutex_unlock(
        &disk->lock
    );


    log_info(
        "Simulated disk formatted."
    );


    return DISK_OK;
}


/* ============================================================
 * Allocate Block
 * ============================================================ */

DiskResult disk_allocate_block(
    Disk *disk,
    int *block_out)
{
    if (disk == NULL ||
        block_out == NULL)
    {
        return DISK_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(
        &disk->lock
    );


    for (int i = 0;
         i < DISK_BLOCK_COUNT;
         ++i)
    {
        if (disk->allocation_map[i] == 0)
        {
            disk->allocation_map[i] = 1;

            disk->used_blocks++;

            memset(
                disk->data +
                    ((size_t)i * DISK_BLOCK_SIZE),
                0,
                DISK_BLOCK_SIZE
            );


            *block_out = i;


            pthread_mutex_unlock(
                &disk->lock
            );


            return DISK_OK;
        }
    }


    pthread_mutex_unlock(
        &disk->lock
    );


    return DISK_NO_FREE_BLOCK;
}


/* ============================================================
 * Free Block
 * ============================================================ */

DiskResult disk_free_block(
    Disk *disk,
    int block_number)
{
    if (disk == NULL)
    {
        return DISK_INVALID_ARGUMENT;
    }


    if (!valid_block(block_number))
    {
        return DISK_INVALID_BLOCK;
    }


    pthread_mutex_lock(
        &disk->lock
    );


    if (disk->allocation_map[block_number] == 0)
    {
        pthread_mutex_unlock(
            &disk->lock
        );

        return DISK_NOT_ALLOCATED;
    }


    disk->allocation_map[block_number] = 0;


    memset(
        disk->data +
            ((size_t)block_number * DISK_BLOCK_SIZE),
        0,
        DISK_BLOCK_SIZE
    );


    if (disk->used_blocks > 0)
    {
        disk->used_blocks--;
    }


    pthread_mutex_unlock(
        &disk->lock
    );


    return DISK_OK;
}


/* ============================================================
 * Block Status
 * ============================================================ */

int disk_block_used(
    Disk *disk,
    int block_number)
{
    int used;


    if (disk == NULL ||
        !valid_block(block_number))
    {
        return 0;
    }


    pthread_mutex_lock(
        &disk->lock
    );


    used =
        disk->allocation_map[block_number] != 0;


    pthread_mutex_unlock(
        &disk->lock
    );


    return used;
}


/* ============================================================
 * Read Block
 * ============================================================ */

DiskResult disk_read_block(
    Disk *disk,
    int block_number,
    void *buffer)
{
    if (disk == NULL ||
        buffer == NULL)
    {
        return DISK_INVALID_ARGUMENT;
    }


    if (!valid_block(block_number))
    {
        return DISK_INVALID_BLOCK;
    }


    pthread_mutex_lock(
        &disk->lock
    );


    if (disk->allocation_map[block_number] == 0)
    {
        pthread_mutex_unlock(
            &disk->lock
        );

        return DISK_NOT_ALLOCATED;
    }


    memcpy(
        buffer,
        disk->data +
            ((size_t)block_number * DISK_BLOCK_SIZE),
        DISK_BLOCK_SIZE
    );


    pthread_mutex_unlock(
        &disk->lock
    );


    return DISK_OK;
}


/* ============================================================
 * Write Block
 * ============================================================ */

DiskResult disk_write_block(
    Disk *disk,
    int block_number,
    const void *buffer)
{
    if (disk == NULL ||
        buffer == NULL)
    {
        return DISK_INVALID_ARGUMENT;
    }


    if (!valid_block(block_number))
    {
        return DISK_INVALID_BLOCK;
    }


    pthread_mutex_lock(
        &disk->lock
    );


    if (disk->allocation_map[block_number] == 0)
    {
        pthread_mutex_unlock(
            &disk->lock
        );

        return DISK_NOT_ALLOCATED;
    }


    memcpy(
        disk->data +
            ((size_t)block_number * DISK_BLOCK_SIZE),
        buffer,
        DISK_BLOCK_SIZE
    );


    pthread_mutex_unlock(
        &disk->lock
    );


    return DISK_OK;
}


/* ============================================================
 * Clear Block
 * ============================================================ */

DiskResult disk_clear_block(
    Disk *disk,
    int block_number)
{
    if (disk == NULL)
    {
        return DISK_INVALID_ARGUMENT;
    }


    if (!valid_block(block_number))
    {
        return DISK_INVALID_BLOCK;
    }


    pthread_mutex_lock(
        &disk->lock
    );


    if (disk->allocation_map[block_number] == 0)
    {
        pthread_mutex_unlock(
            &disk->lock
        );

        return DISK_NOT_ALLOCATED;
    }


    memset(
        disk->data +
            ((size_t)block_number * DISK_BLOCK_SIZE),
        0,
        DISK_BLOCK_SIZE
    );


    pthread_mutex_unlock(
        &disk->lock
    );


    return DISK_OK;
}


/* ============================================================
 * Statistics
 * ============================================================ */

size_t disk_total_blocks(
    Disk *disk)
{
    (void)disk;

    return DISK_BLOCK_COUNT;
}


size_t disk_used_blocks(
    Disk *disk)
{
    size_t result;


    if (disk == NULL)
    {
        return 0;
    }


    pthread_mutex_lock(
        &disk->lock
    );

    result =
        disk->used_blocks;

    pthread_mutex_unlock(
        &disk->lock
    );


    return result;
}


size_t disk_free_blocks(
    Disk *disk)
{
    if (disk == NULL)
    {
        return 0;
    }


    return DISK_BLOCK_COUNT -
           disk_used_blocks(disk);
}


size_t disk_total_bytes(
    Disk *disk)
{
    (void)disk;

    return DISK_TOTAL_SIZE;
}


size_t disk_used_bytes(
    Disk *disk)
{
    return disk_used_blocks(disk) *
           DISK_BLOCK_SIZE;
}


size_t disk_free_bytes(
    Disk *disk)
{
    return disk_free_blocks(disk) *
           DISK_BLOCK_SIZE;
}


/* ============================================================
 * Disk Information
 * ============================================================ */

void disk_print_info(
    Disk *disk)
{
    if (disk == NULL)
    {
        printf(
            "Disk unavailable.\n"
        );

        return;
    }


    printf("\n");
    printf(
        "============================================\n"
    );
    printf(
        "                DISK INFORMATION           \n"
    );
    printf(
        "============================================\n"
    );


    printf(
        "Block size          : %d bytes\n",
        DISK_BLOCK_SIZE
    );

    printf(
        "Total blocks        : %zu\n",
        disk_total_blocks(disk)
    );

    printf(
        "Used blocks         : %zu\n",
        disk_used_blocks(disk)
    );

    printf(
        "Free blocks         : %zu\n",
        disk_free_blocks(disk)
    );

    printf(
        "Total capacity      : %zu bytes\n",
        disk_total_bytes(disk)
    );

    printf(
        "Used capacity       : %zu bytes\n",
        disk_used_bytes(disk)
    );

    printf(
        "Free capacity       : %zu bytes\n",
        disk_free_bytes(disk)
    );


    printf(
        "============================================\n"
    );

    printf("\n");
}


/* ============================================================
 * Disk Allocation Map
 * ============================================================ */

void disk_print_map(
    Disk *disk)
{
    if (disk == NULL)
    {
        printf(
            "Disk unavailable.\n"
        );

        return;
    }


    pthread_mutex_lock(
        &disk->lock
    );


    printf("\n");
    printf(
        "================ DISK MAP ==================\n"
    );


    for (int i = 0;
         i < DISK_BLOCK_COUNT;
         ++i)
    {
        printf(
            "%c",
            disk->allocation_map[i]
                ? '#'
                : '.'
        );


        if ((i + 1) % 32 == 0)
        {
            printf("\n");
        }
    }


    printf(
        "# = allocated    . = free\n"
    );

    printf(
        "============================================\n"
    );


    pthread_mutex_unlock(
        &disk->lock
    );
}


/* ============================================================
 * Result String
 * ============================================================ */

const char *disk_result_string(
    DiskResult result)
{
    switch (result)
    {
        case DISK_OK:
            return "success";

        case DISK_ERROR:
            return "disk error";

        case DISK_INVALID_ARGUMENT:
            return "invalid argument";

        case DISK_INVALID_BLOCK:
            return "invalid block number";

        case DISK_BLOCK_IN_USE:
            return "block is already in use";

        case DISK_NO_FREE_BLOCK:
            return "no free disk blocks";

        case DISK_NOT_ALLOCATED:
            return "block is not allocated";

        case DISK_IO_ERROR:
            return "disk I/O error";

        default:
            return "unknown disk error";
    }
}