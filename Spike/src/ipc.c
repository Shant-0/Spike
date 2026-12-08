/*
 * ============================================================
 * File    : ipc.c
 * Project : Spike OS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Thread-safe simulated IPC message queues.
 * ============================================================
 */

#include "ipc.h"
#include "logger.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/* ============================================================
 * Internal Helpers
 * ============================================================ */

static IPCQueue *find_queue_locked(
    IPCManager *manager,
    int queue_id)
{
    if (manager == NULL)
    {
        return NULL;
    }


    for (size_t i = 0;
         i < IPC_MAX_QUEUES;
         ++i)
    {
        if (manager->queues[i].used &&
            manager->queues[i].id == queue_id)
        {
            return &manager->queues[i];
        }
    }


    return NULL;
}


static IPCQueue *find_queue_by_name_locked(
    IPCManager *manager,
    const char *name)
{
    if (manager == NULL ||
        name == NULL)
    {
        return NULL;
    }


    for (size_t i = 0;
         i < IPC_MAX_QUEUES;
         ++i)
    {
        if (manager->queues[i].used &&
            strcmp(
                manager->queues[i].name,
                name
            ) == 0)
        {
            return &manager->queues[i];
        }
    }


    return NULL;
}


/*
 * Validate message size.
 */
static int valid_message(
    const IPCMessage *message)
{
    if (message == NULL)
    {
        return 0;
    }


    if (message->size >=
        IPC_MESSAGE_DATA_SIZE)
    {
        return 0;
    }


    return 1;
}


/* ============================================================
 * Initialization
 * ============================================================ */

IPCManager *ipc_init(void)
{
    IPCManager *manager;


    manager =
        calloc(
            1,
            sizeof(*manager)
        );


    if (manager == NULL)
    {
        log_error(
            "Failed to allocate IPC manager."
        );

        return NULL;
    }


    if (pthread_mutex_init(
            &manager->lock,
            NULL) != 0)
    {
        log_error(
            "Failed to initialize IPC manager mutex."
        );

        free(manager);

        return NULL;
    }


    manager->queue_count = 0;

    manager->next_queue_id = 1;


    /*
     * Initialize every queue's synchronization objects.
     */
    for (size_t i = 0;
         i < IPC_MAX_QUEUES;
         ++i)
    {
        IPCQueue *queue =
            &manager->queues[i];


        if (pthread_mutex_init(
                &queue->lock,
                NULL) != 0)
        {
            /*
             * Clean up already-created queue mutexes.
             */
            for (size_t j = 0;
                 j < i;
                 ++j)
            {
                pthread_cond_destroy(
                    &manager->queues[j].not_empty
                );

                pthread_cond_destroy(
                    &manager->queues[j].not_full
                );

                pthread_mutex_destroy(
                    &manager->queues[j].lock
                );
            }


            pthread_mutex_destroy(
                &manager->lock
            );

            free(manager);

            return NULL;
        }


        if (pthread_cond_init(
                &queue->not_empty,
                NULL) != 0)
        {
            pthread_mutex_destroy(
                &queue->lock
            );


            for (size_t j = 0;
                 j < i;
                 ++j)
            {
                pthread_cond_destroy(
                    &manager->queues[j].not_empty
                );

                pthread_cond_destroy(
                    &manager->queues[j].not_full
                );

                pthread_mutex_destroy(
                    &manager->queues[j].lock
                );
            }


            pthread_mutex_destroy(
                &manager->lock
            );

            free(manager);

            return NULL;
        }


        if (pthread_cond_init(
                &queue->not_full,
                NULL) != 0)
        {
            pthread_cond_destroy(
                &queue->not_empty
            );

            pthread_mutex_destroy(
                &queue->lock
            );


            for (size_t j = 0;
                 j < i;
                 ++j)
            {
                pthread_cond_destroy(
                    &manager->queues[j].not_empty
                );

                pthread_cond_destroy(
                    &manager->queues[j].not_full
                );

                pthread_mutex_destroy(
                    &manager->queues[j].lock
                );
            }


            pthread_mutex_destroy(
                &manager->lock
            );

            free(manager);

            return NULL;
        }
    }


    log_info(
        "IPC manager initialized."
    );


    return manager;
}


/* ============================================================
 * Shutdown
 * ============================================================ */

void ipc_shutdown(
    IPCManager *manager)
{
    if (manager == NULL)
    {
        return;
    }


    for (size_t i = 0;
         i < IPC_MAX_QUEUES;
         ++i)
    {
        pthread_cond_destroy(
            &manager->queues[i].not_empty
        );

        pthread_cond_destroy(
            &manager->queues[i].not_full
        );

        pthread_mutex_destroy(
            &manager->queues[i].lock
        );
    }


    pthread_mutex_destroy(
        &manager->lock
    );


    log_info(
        "IPC manager shutting down."
    );


    free(manager);
}


/* ============================================================
 * Create Queue
 * ============================================================ */

IPCResult ipc_queue_create(
    IPCManager *manager,
    const char *name,
    int *queue_id)
{
    IPCQueue *queue = NULL;


    if (manager == NULL ||
        name == NULL ||
        queue_id == NULL ||
        name[0] == '\0')
    {
        return IPC_INVALID_ARGUMENT;
    }


    if (strlen(name) >=
        IPC_QUEUE_NAME_SIZE)
    {
        return IPC_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    /*
     * Prevent duplicate queue names.
     */
    if (find_queue_by_name_locked(
            manager,
            name) != NULL)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return IPC_QUEUE_EXISTS;
    }


    /*
     * Find an unused queue slot.
     */
    for (size_t i = 0;
         i < IPC_MAX_QUEUES;
         ++i)
    {
        if (!manager->queues[i].used)
        {
            queue =
                &manager->queues[i];

            break;
        }
    }


    if (queue == NULL)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return IPC_ERROR;
    }


    pthread_mutex_lock(
        &queue->lock
    );


    memset(
        queue->name,
        0,
        sizeof(queue->name)
    );


    snprintf(
        queue->name,
        sizeof(queue->name),
        "%s",
        name
    );


    queue->used = 1;

    queue->id =
        manager->next_queue_id++;

    queue->head = 0;

    queue->tail = 0;

    queue->count = 0;


    manager->queue_count++;


    *queue_id =
        queue->id;


    pthread_mutex_unlock(
        &queue->lock
    );


    pthread_mutex_unlock(
        &manager->lock
    );


    log_info(
        "IPC message queue created."
    );


    return IPC_OK;
}


/* ============================================================
 * Destroy Queue
 * ============================================================ */

IPCResult ipc_queue_destroy(
    IPCManager *manager,
    int queue_id)
{
    IPCQueue *queue;


    if (manager == NULL ||
        queue_id <= 0)
    {
        return IPC_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    queue =
        find_queue_locked(
            manager,
            queue_id
        );


    if (queue == NULL)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return IPC_QUEUE_NOT_FOUND;
    }


    pthread_mutex_lock(
        &queue->lock
    );


    if (queue->count != 0)
    {
        pthread_mutex_unlock(
            &queue->lock
        );

        pthread_mutex_unlock(
            &manager->lock
        );

        return IPC_ERROR;
    }


    queue->used = 0;

    queue->name[0] = '\0';

    queue->head = 0;

    queue->tail = 0;

    queue->count = 0;


    if (manager->queue_count > 0)
    {
        manager->queue_count--;
    }


    pthread_cond_broadcast(
        &queue->not_empty
    );

    pthread_cond_broadcast(
        &queue->not_full
    );


    pthread_mutex_unlock(
        &queue->lock
    );


    pthread_mutex_unlock(
        &manager->lock
    );


    log_info(
        "IPC message queue destroyed."
    );


    return IPC_OK;
}


/* ============================================================
 * Find Queue
 * ============================================================ */

int ipc_queue_find(
    IPCManager *manager,
    const char *name)
{
    int id = -1;


    if (manager == NULL ||
        name == NULL)
    {
        return -1;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    IPCQueue *queue =
        find_queue_by_name_locked(
            manager,
            name
        );


    if (queue != NULL)
    {
        id = queue->id;
    }


    pthread_mutex_unlock(
        &manager->lock
    );


    return id;
}


/* ============================================================
 * Blocking Send
 * ============================================================ */

IPCResult ipc_send(
    IPCManager *manager,
    int queue_id,
    const IPCMessage *message)
{
    IPCQueue *queue;


    if (manager == NULL ||
        message == NULL)
    {
        return IPC_INVALID_ARGUMENT;
    }


    if (!valid_message(message))
    {
        return IPC_MESSAGE_TOO_LARGE;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    queue =
        find_queue_locked(
            manager,
            queue_id
        );


    if (queue == NULL)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return IPC_QUEUE_NOT_FOUND;
    }


    /*
     * We no longer need the manager lock.
     * The queue itself protects queue state.
     */
    pthread_mutex_unlock(
        &manager->lock
    );


    pthread_mutex_lock(
        &queue->lock
    );


    while (queue->count >=
           IPC_QUEUE_CAPACITY)
    {
        pthread_cond_wait(
            &queue->not_full,
            &queue->lock
        );
    }


    queue->messages[queue->tail] =
        *message;


    queue->tail =
        (queue->tail + 1) %
        IPC_QUEUE_CAPACITY;


    queue->count++;


    pthread_cond_signal(
        &queue->not_empty
    );


    pthread_mutex_unlock(
        &queue->lock
    );


    return IPC_OK;
}


/* ============================================================
 * Blocking Receive
 * ============================================================ */

IPCResult ipc_receive(
    IPCManager *manager,
    int queue_id,
    IPCMessage *message)
{
    IPCQueue *queue;


    if (manager == NULL ||
        message == NULL)
    {
        return IPC_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    queue =
        find_queue_locked(
            manager,
            queue_id
        );


    if (queue == NULL)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return IPC_QUEUE_NOT_FOUND;
    }


    pthread_mutex_unlock(
        &manager->lock
    );


    pthread_mutex_lock(
        &queue->lock
    );


    while (queue->count == 0)
    {
        pthread_cond_wait(
            &queue->not_empty,
            &queue->lock
        );
    }


    *message =
        queue->messages[queue->head];


    queue->head =
        (queue->head + 1) %
        IPC_QUEUE_CAPACITY;


    queue->count--;


    pthread_cond_signal(
        &queue->not_full
    );


    pthread_mutex_unlock(
        &queue->lock
    );


    return IPC_OK;
}


/* ============================================================
 * Non-blocking Send
 * ============================================================ */

IPCResult ipc_try_send(
    IPCManager *manager,
    int queue_id,
    const IPCMessage *message)
{
    IPCQueue *queue;


    if (manager == NULL ||
        message == NULL)
    {
        return IPC_INVALID_ARGUMENT;
    }


    if (!valid_message(message))
    {
        return IPC_MESSAGE_TOO_LARGE;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    queue =
        find_queue_locked(
            manager,
            queue_id
        );


    if (queue == NULL)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return IPC_QUEUE_NOT_FOUND;
    }


    pthread_mutex_unlock(
        &manager->lock
    );


    pthread_mutex_lock(
        &queue->lock
    );


    if (queue->count >=
        IPC_QUEUE_CAPACITY)
    {
        pthread_mutex_unlock(
            &queue->lock
        );

        return IPC_QUEUE_FULL;
    }


    queue->messages[queue->tail] =
        *message;


    queue->tail =
        (queue->tail + 1) %
        IPC_QUEUE_CAPACITY;


    queue->count++;


    pthread_cond_signal(
        &queue->not_empty
    );


    pthread_mutex_unlock(
        &queue->lock
    );


    return IPC_OK;
}


/* ============================================================
 * Non-blocking Receive
 * ============================================================ */

IPCResult ipc_try_receive(
    IPCManager *manager,
    int queue_id,
    IPCMessage *message)
{
    IPCQueue *queue;


    if (manager == NULL ||
        message == NULL)
    {
        return IPC_INVALID_ARGUMENT;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    queue =
        find_queue_locked(
            manager,
            queue_id
        );


    if (queue == NULL)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return IPC_QUEUE_NOT_FOUND;
    }


    pthread_mutex_unlock(
        &manager->lock
    );


    pthread_mutex_lock(
        &queue->lock
    );


    if (queue->count == 0)
    {
        pthread_mutex_unlock(
            &queue->lock
        );

        return IPC_QUEUE_EMPTY;
    }


    *message =
        queue->messages[queue->head];


    queue->head =
        (queue->head + 1) %
        IPC_QUEUE_CAPACITY;


    queue->count--;


    pthread_cond_signal(
        &queue->not_full
    );


    pthread_mutex_unlock(
        &queue->lock
    );


    return IPC_OK;
}


/* ============================================================
 * Convenience Send
 * ============================================================ */

IPCResult ipc_send_message(
    IPCManager *manager,
    int queue_id,
    int sender_pid,
    int receiver_pid,
    int message_type,
    const char *data)
{
    IPCMessage message;


    if (data == NULL)
    {
        return IPC_INVALID_ARGUMENT;
    }


    size_t length =
        strlen(data);


    if (length >=
        IPC_MESSAGE_DATA_SIZE)
    {
        return IPC_MESSAGE_TOO_LARGE;
    }


    memset(
        &message,
        0,
        sizeof(message)
    );


    message.sender_pid =
        sender_pid;

    message.receiver_pid =
        receiver_pid;

    message.message_type =
        message_type;

    message.size =
        length;


    memcpy(
        message.data,
        data,
        length
    );


    message.data[length] =
        '\0';


    return ipc_send(
        manager,
        queue_id,
        &message
    );
}


/* ============================================================
 * Queue Information
 * ============================================================ */

size_t ipc_queue_size(
    IPCManager *manager,
    int queue_id)
{
    IPCQueue *queue;
    size_t count = 0;


    if (manager == NULL)
    {
        return 0;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    queue =
        find_queue_locked(
            manager,
            queue_id
        );


    if (queue == NULL)
    {
        pthread_mutex_unlock(
            &manager->lock
        );

        return 0;
    }


    pthread_mutex_lock(
        &queue->lock
    );


    count =
        queue->count;


    pthread_mutex_unlock(
        &queue->lock
    );


    pthread_mutex_unlock(
        &manager->lock
    );


    return count;
}


size_t ipc_queue_capacity(
    IPCManager *manager,
    int queue_id)
{
    IPCQueue *queue;


    if (manager == NULL)
    {
        return 0;
    }


    pthread_mutex_lock(
        &manager->lock
    );


    queue =
        find_queue_locked(
            manager,
            queue_id
        );


    pthread_mutex_unlock(
        &manager->lock
    );


    return queue != NULL
        ? IPC_QUEUE_CAPACITY
        : 0;
}


/* ============================================================
 * Status
 * ============================================================ */

void ipc_print_status(
    IPCManager *manager)
{
    if (manager == NULL)
    {
        printf(
            "IPC manager unavailable.\n"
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
        "                 IPC MESSAGE QUEUES\n"
    );

    printf(
        "============================================================\n"
    );


    printf(
        "%-6s %-24s %-10s %-10s\n",
        "ID",
        "NAME",
        "MESSAGES",
        "CAPACITY"
    );


    printf(
        "------------------------------------------------------------\n"
    );


    int found = 0;


    for (size_t i = 0;
         i < IPC_MAX_QUEUES;
         ++i)
    {
        IPCQueue *queue =
            &manager->queues[i];


        if (!queue->used)
        {
            continue;
        }


        pthread_mutex_lock(
            &queue->lock
        );


        printf(
            "%-6d %-24s %-10zu %-10d\n",
            queue->id,
            queue->name,
            queue->count,
            IPC_QUEUE_CAPACITY
        );


        pthread_mutex_unlock(
            &queue->lock
        );


        found = 1;
    }


    if (!found)
    {
        printf(
            "(no active message queues)\n"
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
 * Result String
 * ============================================================ */

const char *ipc_result_string(
    IPCResult result)
{
    switch (result)
    {
        case IPC_OK:
            return "success";

        case IPC_ERROR:
            return "IPC error";

        case IPC_INVALID_ARGUMENT:
            return "invalid argument";

        case IPC_QUEUE_NOT_FOUND:
            return "message queue not found";

        case IPC_QUEUE_FULL:
            return "message queue is full";

        case IPC_QUEUE_EMPTY:
            return "message queue is empty";

        case IPC_QUEUE_EXISTS:
            return "message queue already exists";

        case IPC_MESSAGE_TOO_LARGE:
            return "message is too large";

        case IPC_PERMISSION_DENIED:
            return "IPC permission denied";

        default:
            return "unknown IPC error";
    }
}