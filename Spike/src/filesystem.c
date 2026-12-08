/*
 * ============================================================
 * File    : filesystem.c
 * Project : Spike OS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Complete simulated filesystem implementation.
 *
 * The filesystem is maintained in memory and provides:
 *
 *     mkdir
 *     rmdir
 *     cd
 *     pwd
 *     ls
 *     touch
 *     cat/read
 *     write
 *     append
 *     rm
 *
 * Paths support:
 *
 *     absolute paths       /home/user
 *     relative paths       documents/file.txt
 *     current directory    .
 *     parent directory     ..
 *     root                 /
 *
 * No dynamic allocation is used for filesystem objects.
 * ============================================================
 */

#include "filesystem.h"
#include "logger.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/* ============================================================
 * Internal Constants
 * ============================================================ */

#define ROOT_DIRECTORY_ID       0
#define ROOT_PARENT_ID         -1


/* ============================================================
 * Internal Helpers
 * ============================================================ */

/*
 * Find a directory by ID.
 *
 * Caller must hold fs->lock.
 */
static FSDirectory *find_directory_by_id(
    FileSystem *fs,
    int id)
{
    if (fs == NULL)
    {
        return NULL;
    }

    for (size_t i = 0;
         i < FS_MAX_DIRECTORIES;
         ++i)
    {
        if (fs->directories[i].used &&
            fs->directories[i].id == id)
        {
            return &fs->directories[i];
        }
    }

    return NULL;
}


/*
 * Find a file by ID.
 *
 * Caller must hold fs->lock.
 */


/*
 * Find a directory by name within a parent.
 *
 * Caller must hold fs->lock.
 */
static FSDirectory *find_child_directory(
    FileSystem *fs,
    int parent_id,
    const char *name)
{
    if (fs == NULL || name == NULL)
    {
        return NULL;
    }

    for (size_t i = 0;
         i < FS_MAX_DIRECTORIES;
         ++i)
    {
        FSDirectory *dir = &fs->directories[i];

        if (dir->used &&
            dir->parent_id == parent_id &&
            strcmp(dir->name, name) == 0)
        {
            return dir;
        }
    }

    return NULL;
}


/*
 * Find a file by name within a parent directory.
 *
 * Caller must hold fs->lock.
 */
static FSFile *find_child_file(
    FileSystem *fs,
    int parent_id,
    const char *name)
{
    if (fs == NULL || name == NULL)
    {
        return NULL;
    }

    for (size_t i = 0;
         i < FS_MAX_FILES;
         ++i)
    {
        FSFile *file = &fs->files[i];

        if (file->used &&
            file->parent_id == parent_id &&
            strcmp(file->name, name) == 0)
        {
            return file;
        }
    }

    return NULL;
}


/*
 * Check whether a directory has child directories.
 *
 * Caller must hold fs->lock.
 */
static int directory_has_child_directories(
    FileSystem *fs,
    int directory_id)
{
    if (fs == NULL)
    {
        return 0;
    }

    for (size_t i = 0;
         i < FS_MAX_DIRECTORIES;
         ++i)
    {
        if (fs->directories[i].used &&
            fs->directories[i].parent_id == directory_id)
        {
            return 1;
        }
    }

    return 0;
}


/*
 * Check whether a directory contains files.
 *
 * Caller must hold fs->lock.
 */
static int directory_has_files(
    FileSystem *fs,
    int directory_id)
{
    if (fs == NULL)
    {
        return 0;
    }

    for (size_t i = 0;
         i < FS_MAX_FILES;
         ++i)
    {
        if (fs->files[i].used &&
            fs->files[i].parent_id == directory_id)
        {
            return 1;
        }
    }

    return 0;
}


/*
 * Validate a filename.
 */
static int valid_name(const char *name)
{
    if (name == NULL ||
        name[0] == '\0')
    {
        return 0;
    }

    if (strcmp(name, ".") == 0 ||
        strcmp(name, "..") == 0)
    {
        return 0;
    }

    if (strlen(name) >= MAX_FILENAME_LEN)
    {
        return 0;
    }

    /*
     * '/' is never valid inside a single filename.
     */
    if (strchr(name, '/') != NULL)
    {
        return 0;
    }

    return 1;
}


/*
 * Extract the next path component.
 *
 * path_pos points to the current location in the path.
 *
 * Returns:
 *
 *     1  component extracted
 *     0  end of path
 *    -1  component too long
 */
static int next_path_component(
    const char *path,
    size_t *path_pos,
    char *component,
    size_t component_size)
{
    size_t start;
    size_t length;

    if (path == NULL ||
        path_pos == NULL ||
        component == NULL ||
        component_size == 0)
    {
        return -1;
    }

    /*
     * Skip '/' characters.
     */
    while (path[*path_pos] == '/')
    {
        (*path_pos)++;
    }

    /*
     * End of path.
     */
    if (path[*path_pos] == '\0')
    {
        component[0] = '\0';
        return 0;
    }

    start = *path_pos;

    while (path[*path_pos] != '\0' &&
           path[*path_pos] != '/')
    {
        (*path_pos)++;
    }

    length = *path_pos - start;

    if (length == 0)
    {
        return 0;
    }

    if (length >= component_size)
    {
        return -1;
    }

    memcpy(
        component,
        path + start,
        length
    );

    component[length] = '\0';

    return 1;
}


/*
 * Resolve a directory path.
 *
 * Supports:
 *
 *     /
 *     .
 *     ..
 *     /home/user
 *     home/user
 *
 * Caller must hold fs->lock.
 */
static FSDirectory *resolve_directory_locked(
    FileSystem *fs,
    const char *path)
{
    size_t position = 0;
    char component[MAX_FILENAME_LEN];

    FSDirectory *current;


    if (fs == NULL ||
        path == NULL ||
        path[0] == '\0')
    {
        return NULL;
    }


    /*
     * Absolute path starts at root.
     */
    if (path[0] == '/')
    {
        current =
            find_directory_by_id(
                fs,
                ROOT_DIRECTORY_ID
            );
    }
    else
    {
        current =
            find_directory_by_id(
                fs,
                fs->current_directory_id
            );
    }


    if (current == NULL)
    {
        return NULL;
    }


    while (1)
    {
        int result;

        result =
            next_path_component(
                path,
                &position,
                component,
                sizeof(component)
            );

        if (result == 0)
        {
            break;
        }

        if (result < 0)
        {
            return NULL;
        }


        /*
         * Current directory.
         */
        if (strcmp(component, ".") == 0)
        {
            continue;
        }


        /*
         * Parent directory.
         */
        if (strcmp(component, "..") == 0)
        {
            if (current->parent_id != ROOT_PARENT_ID)
            {
                FSDirectory *parent =
                    find_directory_by_id(
                        fs,
                        current->parent_id
                    );

                if (parent == NULL)
                {
                    return NULL;
                }

                current = parent;
            }

            continue;
        }


        /*
         * Normal directory name.
         */
        FSDirectory *child =
            find_child_directory(
                fs,
                current->id,
                component
            );

        if (child == NULL)
        {
            return NULL;
        }

        current = child;
    }


    return current;
}


/*
 * Resolve the parent directory of a path and extract the final
 * component.
 *
 * Example:
 *
 *     /home/user/test.txt
 *
 * results in:
 *
 *     parent = /home/user
 *     name   = test.txt
 *
 * Caller must hold fs->lock.
 */
static int resolve_parent_locked(
    FileSystem *fs,
    const char *path,
    FSDirectory **parent_out,
    char *name_out,
    size_t name_size)
{
    size_t length;
    size_t slash_position;
    char parent_path[MAX_PATH_LEN];

    FSDirectory *parent;


    if (fs == NULL ||
        path == NULL ||
        parent_out == NULL ||
        name_out == NULL ||
        name_size == 0)
    {
        return FS_INVALID_ARGUMENT;
    }


    if (path[0] == '\0')
    {
        return FS_INVALID_PATH;
    }


    length = strlen(path);

    if (length >= MAX_PATH_LEN)
    {
        return FS_PATH_TOO_LONG;
    }


    /*
     * Remove trailing '/' characters except for root.
     */
    while (length > 1 &&
           path[length - 1] == '/')
    {
        length--;
    }


    /*
     * Find the final '/'.
     */
    slash_position = length;

    while (slash_position > 0 &&
           path[slash_position - 1] != '/')
    {
        slash_position--;
    }


    /*
     * Extract final name.
     */
    {
        const char *name_start =
            path + slash_position;

        size_t name_length =
            length - slash_position;

        if (name_length == 0)
        {
            return FS_INVALID_PATH;
        }

        if (name_length >= name_size)
        {
            return FS_NAME_TOO_LONG;
        }

        memcpy(
            name_out,
            name_start,
            name_length
        );

        name_out[name_length] = '\0';
    }


    /*
     * Validate final name.
     */
    if (!valid_name(name_out))
    {
        return FS_INVALID_PATH;
    }


    /*
     * Build parent path.
     */
    if (slash_position == 0)
    {
        /*
         * Relative path such as:
         *
         *     file.txt
         *
         * means the current directory.
         */
        parent = find_directory_by_id(
            fs,
            fs->current_directory_id
        );
    }
    else if (slash_position == 1 &&
             path[0] == '/')
    {
        /*
         * /file.txt
         *
         * Parent is root.
         */
        parent = find_directory_by_id(
            fs,
            ROOT_DIRECTORY_ID
        );
    }
    else
    {
        /*
         * Copy everything before the final component.
         */
        size_t parent_length =
            slash_position;

        if (parent_length >= sizeof(parent_path))
        {
            return FS_PATH_TOO_LONG;
        }

        memcpy(
            parent_path,
            path,
            parent_length
        );

        parent_path[parent_length] = '\0';

        /*
         * If parent path ends with '/', remove it.
         */
        while (parent_length > 1 &&
               parent_path[parent_length - 1] == '/')
        {
            parent_path[parent_length - 1] = '\0';
            parent_length--;
        }

        /*
         * Relative paths need special handling.
         */
        if (parent_path[0] == '\0')
        {
            parent = find_directory_by_id(
                fs,
                fs->current_directory_id
            );
        }
        else
        {
            parent =
                resolve_directory_locked(
                    fs,
                    parent_path
                );
        }
    }


    if (parent == NULL)
    {
        return FS_NOT_FOUND;
    }


    *parent_out = parent;

    return FS_OK;
}


/*
 * Find a file from a complete path.
 *
 * Caller must hold fs->lock.
 */
static FSFile *resolve_file_locked(
    FileSystem *fs,
    const char *path)
{
    FSDirectory *parent;
    char name[MAX_FILENAME_LEN];

    int result;


    result =
        resolve_parent_locked(
            fs,
            path,
            &parent,
            name,
            sizeof(name)
        );

    if (result != FS_OK)
    {
        return NULL;
    }


    return find_child_file(
        fs,
        parent->id,
        name
    );
}


/*
 * Find a directory from a complete path.
 *
 * Caller must hold fs->lock.
 */
static FSDirectory *resolve_any_directory_locked(
    FileSystem *fs,
    const char *path)
{
    return resolve_directory_locked(
        fs,
        path
    );
}


/*
 * Build the absolute path of a directory.
 *
 * Caller must hold fs->lock.
 */
static int build_directory_path_locked(
    FileSystem *fs,
    int directory_id,
    char *buffer,
    size_t buffer_size)
{
    int ids[FS_MAX_DIRECTORIES];
    size_t depth = 0;

    FSDirectory *current;


    if (fs == NULL ||
        buffer == NULL ||
        buffer_size == 0)
    {
        return FS_INVALID_ARGUMENT;
    }


    current =
        find_directory_by_id(
            fs,
            directory_id
        );


    if (current == NULL)
    {
        return FS_NOT_FOUND;
    }


    /*
     * Walk from current directory to root.
     */
    while (current != NULL &&
           current->parent_id != ROOT_PARENT_ID)
    {
        if (depth >= FS_MAX_DIRECTORIES)
        {
            return FS_ERROR;
        }

        ids[depth++] = current->id;

        current =
            find_directory_by_id(
                fs,
                current->parent_id
            );
    }


    /*
     * Root.
     */
    if (depth == 0)
    {
        if (buffer_size < 2)
        {
            return FS_PATH_TOO_LONG;
        }

        strcpy(buffer, "/");

        return FS_OK;
    }


    /*
     * Start with root.
     */
    if (buffer_size < 2)
    {
        return FS_PATH_TOO_LONG;
    }

    buffer[0] = '/';
    buffer[1] = '\0';


    /*
     * Add directory names from root to current.
     */
    for (size_t i = depth;
         i > 0;
         --i)
    {
        FSDirectory *dir =
            find_directory_by_id(
                fs,
                ids[i - 1]
            );

        if (dir == NULL)
        {
            return FS_ERROR;
        }


        size_t current_length =
            strlen(buffer);

        size_t name_length =
            strlen(dir->name);


        /*
         * Need one extra '/' only when buffer isn't root.
         */
        size_t required =
            current_length +
            name_length +
            2;


        if (required > buffer_size)
        {
            return FS_PATH_TOO_LONG;
        }


        if (current_length > 1)
        {
            strcat(buffer, "/");
        }


        strcat(buffer, dir->name);
    }


    return FS_OK;
}


/*
 * Find a free directory slot.
 *
 * Caller must hold fs->lock.
 */
static FSDirectory *allocate_directory_slot(
    FileSystem *fs)
{
    if (fs == NULL)
    {
        return NULL;
    }

    for (size_t i = 0;
         i < FS_MAX_DIRECTORIES;
         ++i)
    {
        if (!fs->directories[i].used)
        {
            return &fs->directories[i];
        }
    }

    return NULL;
}


/*
 * Find a free file slot.
 *
 * Caller must hold fs->lock.
 */
static FSFile *allocate_file_slot(
    FileSystem *fs)
{
    if (fs == NULL)
    {
        return NULL;
    }

    for (size_t i = 0;
         i < FS_MAX_FILES;
         ++i)
    {
        if (!fs->files[i].used)
        {
            return &fs->files[i];
        }
    }

    return NULL;
}


/* ============================================================
 * Initialization
 * ============================================================ */

FileSystem *filesystem_init(Disk *disk)
{
    FileSystem *fs;


    fs = calloc(1, sizeof(*fs));

    if (fs == NULL)
    {
        logger_log(
            LOG_ERROR,
            "Failed to allocate filesystem."
        );

        return NULL;
    }


    /*
     * Initialize filesystem mutex.
     */
    if (pthread_mutex_init(&fs->lock, NULL) != 0)
    {
        logger_log(
            LOG_ERROR,
            "Failed to initialize filesystem mutex."
        );

        free(fs);

        return NULL;
    }


    fs->disk = disk;

    fs->directory_count = 1;
    fs->file_count = 0;

    fs->next_directory_id = 1;
    fs->next_file_id = 1;

    fs->current_directory_id =
        ROOT_DIRECTORY_ID;


    /*
     * Create root directory.
     */
    fs->directories[0].used = 1;
    fs->directories[0].id =
        ROOT_DIRECTORY_ID;

    fs->directories[0].parent_id =
        ROOT_PARENT_ID;

    snprintf(
        fs->directories[0].name,
        sizeof(fs->directories[0].name),
        "/"
    );


    logger_log(
        LOG_INFO,
        "Filesystem initialized."
    );


    return fs;
}


/* ============================================================
 * Shutdown
 * ============================================================ */

void filesystem_shutdown(FileSystem *fs)
{
    if (fs == NULL)
    {
        return;
    }


    logger_log(
        LOG_INFO,
        "Filesystem shutting down."
    );


    pthread_mutex_destroy(
        &fs->lock
    );


    free(fs);
}


/* ============================================================
 * mkdir
 * ============================================================ */

int fs_mkdir(FileSystem *fs,
             const char *path)
{
    FSDirectory *parent;
    FSDirectory *directory;

    char name[MAX_FILENAME_LEN];

    int result;


    if (fs == NULL ||
        path == NULL)
    {
        return FS_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(&fs->lock);


    result =
        resolve_parent_locked(
            fs,
            path,
            &parent,
            name,
            sizeof(name)
        );


    if (result != FS_OK)
    {
        pthread_mutex_unlock(&fs->lock);
        return result;
    }


    /*
     * Check if a directory with the same name exists.
     */
    if (find_child_directory(
            fs,
            parent->id,
            name) != NULL)
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_ALREADY_EXISTS;
    }


    /*
     * Check if a file with the same name exists.
     */
    if (find_child_file(
            fs,
            parent->id,
            name) != NULL)
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_ALREADY_EXISTS;
    }


    /*
     * Find free directory slot.
     */
    directory =
        allocate_directory_slot(fs);

    if (directory == NULL)
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_TOO_MANY_DIRECTORIES;
    }


    memset(
        directory,
        0,
        sizeof(*directory)
    );


    directory->used = 1;
    directory->id = fs->next_directory_id++;
    directory->parent_id = parent->id;


    snprintf(
        directory->name,
        sizeof(directory->name),
        "%s",
        name
    );


    fs->directory_count++;


    pthread_mutex_unlock(&fs->lock);


    logger_log(
        LOG_INFO,
        "Directory created: '%s'.",
        path
    );


    return FS_OK;
}


/* ============================================================
 * rmdir
 * ============================================================ */

int fs_rmdir(FileSystem *fs,
              const char *path)
{
    FSDirectory *directory;


    if (fs == NULL ||
        path == NULL)
    {
        return FS_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(&fs->lock);


    directory =
        resolve_any_directory_locked(
            fs,
            path
        );


    if (directory == NULL)
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_NOT_FOUND;
    }


    /*
     * Root cannot be removed.
     */
    if (directory->id == ROOT_DIRECTORY_ID)
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_PERMISSION_DENIED;
    }


    /*
     * Don't remove the current directory.
     */
    if (directory->id ==
        fs->current_directory_id)
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_PERMISSION_DENIED;
    }


    /*
     * Directory must be empty.
     */
    if (directory_has_child_directories(
            fs,
            directory->id) ||
        directory_has_files(
            fs,
            directory->id))
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_DIRECTORY_NOT_EMPTY;
    }


    logger_log(
        LOG_INFO,
        "Directory removed: '%s'.",
        path
    );


    directory->used = 0;

    if (fs->directory_count > 0)
    {
        fs->directory_count--;
    }


    pthread_mutex_unlock(&fs->lock);


    return FS_OK;
}


/* ============================================================
 * cd
 * ============================================================ */

int fs_cd(FileSystem *fs,
          const char *path)
{
    FSDirectory *directory;


    if (fs == NULL ||
        path == NULL)
    {
        return FS_INVALID_ARGUMENT;
    }


    if (path[0] == '\0')
    {
        return FS_INVALID_PATH;
    }


    pthread_mutex_lock(&fs->lock);


    directory =
        resolve_directory_locked(
            fs,
            path
        );


    if (directory == NULL)
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_NOT_FOUND;
    }


    fs->current_directory_id =
        directory->id;


    pthread_mutex_unlock(&fs->lock);


    logger_log(
        LOG_INFO,
        "Changed directory to '%s'.",
        path
    );


    return FS_OK;
}


/* ============================================================
 * pwd
 * ============================================================ */

int fs_getcwd(FileSystem *fs,
              char *buffer,
              size_t buffer_size)
{
    int result;


    if (fs == NULL ||
        buffer == NULL ||
        buffer_size == 0)
    {
        return FS_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(&fs->lock);


    result =
        build_directory_path_locked(
            fs,
            fs->current_directory_id,
            buffer,
            buffer_size
        );


    pthread_mutex_unlock(&fs->lock);


    return result;
}


int fs_pwd(FileSystem *fs)
{
    char path[MAX_PATH_LEN];

    int result;


    result =
        fs_getcwd(
            fs,
            path,
            sizeof(path)
        );


    if (result != FS_OK)
    {
        return result;
    }


    printf("%s\n", path);

    return FS_OK;
}


/* ============================================================
 * ls
 * ============================================================ */

int fs_ls(FileSystem *fs,
          const char *path)
{
    FSDirectory *directory;


    if (fs == NULL)
    {
        return FS_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(&fs->lock);


    /*
     * NULL/empty path means current directory.
     */
    if (path == NULL ||
        path[0] == '\0')
    {
        directory =
            find_directory_by_id(
                fs,
                fs->current_directory_id
            );
    }
    else
    {
        directory =
            resolve_directory_locked(
                fs,
                path
            );
    }


    if (directory == NULL)
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_NOT_FOUND;
    }


    printf("\n");
    printf(
        "%-8s %-30s %-10s\n",
        "TYPE",
        "NAME",
        "SIZE"
    );

    printf(
        "--------------------------------------------------\n"
    );


    int entries = 0;


    /*
     * Directories.
     */
    for (size_t i = 0;
         i < FS_MAX_DIRECTORIES;
         ++i)
    {
        FSDirectory *child =
            &fs->directories[i];

        if (!child->used ||
            child->parent_id != directory->id)
        {
            continue;
        }


        printf(
            "%-8s %-30s %-10s\n",
            "DIR",
            child->name,
            "-"
        );

        entries++;
    }


    /*
     * Files.
     */
    for (size_t i = 0;
         i < FS_MAX_FILES;
         ++i)
    {
        FSFile *file =
            &fs->files[i];

        if (!file->used ||
            file->parent_id != directory->id)
        {
            continue;
        }


        printf(
            "%-8s %-30s %-10zu\n",
            "FILE",
            file->name,
            file->size
        );

        entries++;
    }


    if (entries == 0)
    {
        printf("(empty)\n");
    }


    printf("\n");


    pthread_mutex_unlock(&fs->lock);


    return FS_OK;
}


/* ============================================================
 * touch
 * ============================================================ */

int fs_touch(FileSystem *fs,
             const char *path)
{
    FSDirectory *parent;
    FSFile *file;

    char name[MAX_FILENAME_LEN];

    int result;


    if (fs == NULL ||
        path == NULL)
    {
        return FS_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(&fs->lock);


    result =
        resolve_parent_locked(
            fs,
            path,
            &parent,
            name,
            sizeof(name)
        );


    if (result != FS_OK)
    {
        pthread_mutex_unlock(&fs->lock);

        return result;
    }


    /*
     * File already exists.
     *
     * touch traditionally updates timestamps, but this simulator
     * doesn't maintain a separate modification timestamp yet, so
     * we simply report that the file already exists.
     */
    if (find_child_file(
            fs,
            parent->id,
            name) != NULL)
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_ALREADY_EXISTS;
    }


    /*
     * A directory cannot share the same name.
     */
    if (find_child_directory(
            fs,
            parent->id,
            name) != NULL)
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_ALREADY_EXISTS;
    }


    file =
        allocate_file_slot(fs);


    if (file == NULL)
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_TOO_MANY_FILES;
    }


    memset(
        file,
        0,
        sizeof(*file)
    );


    file->used = 1;

    file->id =
        fs->next_file_id++;

    file->parent_id =
        parent->id;


    snprintf(
        file->name,
        sizeof(file->name),
        "%s",
        name
    );


    file->size = 0;
    file->data[0] = '\0';


    fs->file_count++;


    pthread_mutex_unlock(&fs->lock);


    logger_log(
        LOG_INFO,
        "File created: '%s'.",
        path
    );


    return FS_OK;
}


/* ============================================================
 * rm
 * ============================================================ */

int fs_rm(FileSystem *fs,
          const char *path)
{
    FSFile *file;


    if (fs == NULL ||
        path == NULL)
    {
        return FS_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(&fs->lock);


    file =
        resolve_file_locked(
            fs,
            path
        );


    if (file == NULL)
    {
        /*
         * The path may refer to a directory.
         */
        FSDirectory *directory =
            resolve_directory_locked(
                fs,
                path
            );

        pthread_mutex_unlock(&fs->lock);


        if (directory != NULL)
        {
            return FS_IS_DIRECTORY;
        }


        return FS_NOT_FOUND;
    }


    logger_log(
        LOG_INFO,
        "File removed: '%s'.",
        path
    );


    memset(
        file,
        0,
        sizeof(*file)
    );


    if (fs->file_count > 0)
    {
        fs->file_count--;
    }


    pthread_mutex_unlock(&fs->lock);


    return FS_OK;
}


/* ============================================================
 * read / cat
 * ============================================================ */

int fs_read(FileSystem *fs,
            const char *path,
            char *buffer,
            size_t buffer_size)
{
    FSFile *file;


    if (fs == NULL ||
        path == NULL ||
        buffer == NULL ||
        buffer_size == 0)
    {
        return FS_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(&fs->lock);


    file =
        resolve_file_locked(
            fs,
            path
        );


    if (file == NULL)
    {
        /*
         * Check if path is a directory.
         */
        FSDirectory *directory =
            resolve_directory_locked(
                fs,
                path
            );

        pthread_mutex_unlock(&fs->lock);


        if (directory != NULL)
        {
            return FS_IS_DIRECTORY;
        }


        return FS_NOT_FOUND;
    }


    /*
     * Buffer must have room for terminating '\0'.
     */
    if (file->size + 1 > buffer_size)
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_FILE_TOO_LARGE;
    }


    memcpy(
        buffer,
        file->data,
        file->size
    );


    buffer[file->size] = '\0';


    pthread_mutex_unlock(&fs->lock);


    return FS_OK;
}


/*
 * Convenience function for shell "cat".
 */
/* ============================================================
 * write
 * ============================================================ */

int fs_write(FileSystem *fs,
             const char *path,
             const char *data)
{
    FSFile *file;
    size_t data_length;


    if (fs == NULL ||
        path == NULL ||
        data == NULL)
    {
        return FS_INVALID_ARGUMENT;
    }


    data_length =
        strlen(data);


    if (data_length >= FS_MAX_FILE_SIZE)
    {
        return FS_FILE_TOO_LARGE;
    }


    pthread_mutex_lock(&fs->lock);


    file =
        resolve_file_locked(
            fs,
            path
        );


    if (file == NULL)
    {
        /*
         * If the path is a directory, return the correct error.
         */
        FSDirectory *directory =
            resolve_directory_locked(
                fs,
                path
            );

        pthread_mutex_unlock(&fs->lock);


        if (directory != NULL)
        {
            return FS_IS_DIRECTORY;
        }


        return FS_NOT_FOUND;
    }


    memcpy(
        file->data,
        data,
        data_length
    );


    file->data[data_length] = '\0';

    file->size = data_length;


    pthread_mutex_unlock(&fs->lock);


    logger_log(
        LOG_INFO,
        "Wrote %zu bytes to '%s'.",
        data_length,
        path
    );


    return FS_OK;
}


/* ============================================================
 * append
 * ============================================================ */

int fs_append(FileSystem *fs,
              const char *path,
              const char *data)
{
    FSFile *file;

    size_t data_length;
    size_t new_size;


    if (fs == NULL ||
        path == NULL ||
        data == NULL)
    {
        return FS_INVALID_ARGUMENT;
    }


    data_length =
        strlen(data);


    pthread_mutex_lock(&fs->lock);


    file =
        resolve_file_locked(
            fs,
            path
        );


    if (file == NULL)
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_NOT_FOUND;
    }


    new_size =
        file->size + data_length;


    if (new_size >= FS_MAX_FILE_SIZE)
    {
        pthread_mutex_unlock(&fs->lock);

        return FS_FILE_TOO_LARGE;
    }


    memcpy(
        file->data + file->size,
        data,
        data_length
    );


    file->size = new_size;

    file->data[file->size] = '\0';


    pthread_mutex_unlock(&fs->lock);


    logger_log(
        LOG_INFO,
        "Appended %zu bytes to '%s'.",
        data_length,
        path
    );


    return FS_OK;
}


/* ============================================================
 * Statistics
 * ============================================================ */

size_t fs_file_count(FileSystem *fs)
{
    size_t count;


    if (fs == NULL)
    {
        return 0;
    }


    pthread_mutex_lock(&fs->lock);

    count = fs->file_count;

    pthread_mutex_unlock(&fs->lock);


    return count;
}


size_t fs_directory_count(FileSystem *fs)
{
    size_t count;


    if (fs == NULL)
    {
        return 0;
    }


    pthread_mutex_lock(&fs->lock);

    count = fs->directory_count;

    pthread_mutex_unlock(&fs->lock);


    return count;
}


/* ============================================================
 * Result String
 * ============================================================ */

const char *fs_result_string(FSResult result)
{
    switch (result)
    {
        case FS_OK:
            return "success";

        case FS_ERROR:
            return "filesystem error";

        case FS_INVALID_ARGUMENT:
            return "invalid argument";

        case FS_NOT_FOUND:
            return "path not found";

        case FS_ALREADY_EXISTS:
            return "file or directory already exists";

        case FS_NOT_DIRECTORY:
            return "not a directory";

        case FS_IS_DIRECTORY:
            return "path is a directory";

        case FS_DIRECTORY_NOT_EMPTY:
            return "directory is not empty";

        case FS_NOT_EMPTY:
            return "directory is not empty";

        case FS_TOO_MANY_FILES:
            return "maximum number of files reached";

        case FS_TOO_MANY_DIRECTORIES:
            return "maximum number of directories reached";

        case FS_NAME_TOO_LONG:
            return "name is too long";

        case FS_PATH_TOO_LONG:
            return "path is too long";

        case FS_FILE_TOO_LARGE:
            return "file is too large";

        case FS_INVALID_PATH:
            return "invalid path";

        case FS_PERMISSION_DENIED:
            return "operation not permitted";

        default:
            return "unknown filesystem error";
    }
}


/* ============================================================
 * Filesystem Information
 * ============================================================ */

void fs_print_info(FileSystem *fs)
{
    size_t files;
    size_t directories;


    if (fs == NULL)
    {
        printf("Filesystem unavailable.\n");
        return;
    }


    files =
        fs_file_count(fs);

    directories =
        fs_directory_count(fs);


    printf("\n");
    printf("============================================\n");
    printf("              FILESYSTEM INFO               \n");
    printf("============================================\n");

    printf(
        "Directories        : %zu / %d\n",
        directories,
        FS_MAX_DIRECTORIES
    );

    printf(
        "Files              : %zu / %d\n",
        files,
        FS_MAX_FILES
    );

    printf(
        "Maximum file size  : %d bytes\n",
        FS_MAX_FILE_SIZE
    );

    printf(
        "Current directory  : "
    );

    fs_pwd(fs);

    printf(
        "============================================\n"
    );
}


/* ============================================================
 * Shell Convenience
 * ============================================================
 *
 * fs_cat_print() is intentionally kept private.
 *
 * The command layer can implement:
 *
 *     cat file.txt
 *
 * by calling fs_read() and printing the returned data.
 *
 * This keeps filesystem.c focused on filesystem state rather
 * than shell presentation.
 * ============================================================
 */