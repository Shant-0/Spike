/*
 * ============================================================
 * File    : filesystem.h
 * Project : Spike OS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Simulated in-memory filesystem.
 *
 * Supported operations:
 *
 *     ls
 *     pwd
 *     cd
 *     mkdir
 *     rmdir
 *     touch
 *     cat / read
 *     write
 *     rm
 *
 * The filesystem maintains:
 *
 *     - directories
 *     - files
 *     - parent/child relationships
 *     - current working directory
 *     - file contents
 *
 * The Disk pointer is retained as the filesystem's simulated
 * storage backend. The filesystem does not assume any specific
 * Disk implementation.
 * ============================================================
 */

#ifndef SPIKE_FILESYSTEM_H
#define SPIKE_FILESYSTEM_H

#include <stddef.h>
#include <pthread.h>

#include "config.h"


/*
 * Disk is implemented by disk.c.
 *
 * The filesystem only needs the pointer and does not need to
 * know the internal representation of Disk.
 */
typedef struct Disk Disk;


/* ============================================================
 * Filesystem Limits
 * ============================================================ */

#define FS_MAX_FILES           256
#define FS_MAX_DIRECTORIES     128
#define FS_MAX_FILE_SIZE       4096


/* ============================================================
 * Filesystem Result Codes
 * ============================================================ */

typedef enum
{
    FS_OK = 0,

    FS_ERROR = -1,
    FS_INVALID_ARGUMENT = -2,
    FS_NOT_FOUND = -3,
    FS_ALREADY_EXISTS = -4,
    FS_NOT_DIRECTORY = -5,
    FS_IS_DIRECTORY = -6,
    FS_DIRECTORY_NOT_EMPTY = -7,
    FS_NOT_EMPTY = -8,
    FS_TOO_MANY_FILES = -9,
    FS_TOO_MANY_DIRECTORIES = -10,
    FS_NAME_TOO_LONG = -11,
    FS_PATH_TOO_LONG = -12,
    FS_FILE_TOO_LARGE = -13,
    FS_INVALID_PATH = -14,
    FS_PERMISSION_DENIED = -15

} FSResult;


/* ============================================================
 * Filesystem Objects
 * ============================================================ */

typedef struct
{
    int used;

    int id;

    char name[MAX_FILENAME_LEN];

    /*
     * Parent directory ID.
     *
     * Root directory has parent = -1.
     */
    int parent_id;

} FSDirectory;


typedef struct
{
    int used;

    int id;

    char name[MAX_FILENAME_LEN];

    /*
     * Directory containing this file.
     */
    int parent_id;

    /*
     * File contents.
     */
    char data[FS_MAX_FILE_SIZE];

    size_t size;

} FSFile;


/* ============================================================
 * Filesystem
 * ============================================================ */

typedef struct FileSystem
{
    /*
     * Simulated disk backend.
     *
     * The filesystem does not own this pointer.
     */
    Disk *disk;

    /*
     * Directory table.
     */
    FSDirectory directories[FS_MAX_DIRECTORIES];

    /*
     * File table.
     */
    FSFile files[FS_MAX_FILES];

    /*
     * Number of allocated directory/file slots.
     */
    size_t directory_count;
    size_t file_count;

    /*
     * ID counters.
     */
    int next_directory_id;
    int next_file_id;

    /*
     * Current working directory.
     */
    int current_directory_id;

    /*
     * Protects filesystem state.
     */
    pthread_mutex_t lock;

} FileSystem;


/* ============================================================
 * Initialization / Shutdown
 * ============================================================ */

/*
 * Initialize the filesystem.
 *
 * Creates the root directory.
 *
 * Returns:
 *
 *     FileSystem* on success
 *     NULL on failure
 */
FileSystem *filesystem_init(Disk *disk);


/*
 * Shut down the filesystem.
 *
 * The Disk object is NOT destroyed here because the filesystem
 * does not own it.
 */
void filesystem_shutdown(FileSystem *fs);


/* ============================================================
 * Directory Operations
 * ============================================================ */

/*
 * Create a directory.
 *
 * Example:
 *
 *     fs_mkdir(fs, "/home");
 *     fs_mkdir(fs, "documents");
 */
int fs_mkdir(FileSystem *fs,
            const char *path);


/*
 * Remove an empty directory.
 *
 * Root directory cannot be removed.
 */
int fs_rmdir(FileSystem *fs,
             const char *path);


/*
 * Change the current working directory.
 */
int fs_cd(FileSystem *fs,
          const char *path);


/*
 * Print directory contents.
 *
 * If path is NULL or empty, the current directory is listed.
 */
int fs_ls(FileSystem *fs,
          const char *path);


/*
 * Print the current working directory.
 */
int fs_pwd(FileSystem *fs);


/*
 * Get the current path.
 *
 * The resulting string is written into buffer.
 */
int fs_getcwd(FileSystem *fs,
              char *buffer,
              size_t buffer_size);


/* ============================================================
 * File Operations
 * ============================================================ */

/*
 * Create an empty file.
 */
int fs_touch(FileSystem *fs,
             const char *path);


/*
 * Remove a file.
 */
int fs_rm(FileSystem *fs,
          const char *path);


/*
 * Read a file.
 *
 * The file contents are copied into buffer.
 */
int fs_read(FileSystem *fs,
            const char *path,
            char *buffer,
            size_t buffer_size);


/*
 * Write/replace file contents.
 */
int fs_write(FileSystem *fs,
             const char *path,
             const char *data);


/*
 * Append data to an existing file.
 */
int fs_append(FileSystem *fs,
              const char *path,
              const char *data);


/* ============================================================
 * Information
 * ============================================================ */

/*
 * Return number of files.
 */
size_t fs_file_count(FileSystem *fs);


/*
 * Return number of directories.
 */
size_t fs_directory_count(FileSystem *fs);


/*
 * Convert filesystem result code to readable text.
 */
const char *fs_result_string(FSResult result);


/*
 * Print filesystem statistics.
 */
void fs_print_info(FileSystem *fs);

#endif /* SPIKE_FILESYSTEM_H */