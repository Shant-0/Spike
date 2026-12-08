/*
 * ============================================================
 * File    : ipc.h
 * Project : Spike OS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Simulated Inter-Process Communication subsystem.
 *
 * Implements message queues similar to an OS IPC mechanism.
 *
 * Processes communicate using:
 *
 *     IPC message queues
 *
 * Every message contains:
 *
 *     - sender PID
 *     - receiver PID
 *     - message type
 *     - message data
 *
 * The queue is thread-safe and supports both blocking and
 * non-blocking operations.
 * ============================================================
 */

#ifndef SPIKE_IPC_H
#define SPIKE_IPC_H

#include <stddef.h>
#include <pthread.h>

#include "config.h"


/* ============================================================
 * IPC Configuration
 * ============================================================ */

#define IPC_MAX_QUEUES          MAX_MESSAGES
#define IPC_QUEUE_CAPACITY      MAX_MESSAGES
#define IPC_MESSAGE_DATA_SIZE   MAX_MESSAGE_LENGTH
#define IPC_QUEUE_NAME_SIZE     64


/* ============================================================
 * IPC Result Codes
 * ============================================================ */

typedef enum
{
    IPC_OK = 0,

    IPC_ERROR = -1,
    IPC_INVALID_ARGUMENT = -2,
    IPC_QUEUE_NOT_FOUND = -3,
    IPC_QUEUE_FULL = -4,
    IPC_QUEUE_EMPTY = -5,
    IPC_QUEUE_EXISTS = -6,
    IPC_MESSAGE_TOO_LARGE = -7,
    IPC_PERMISSION_DENIED = -8

} IPCResult;


/* ============================================================
 * IPC Message
 * ============================================================ */

typedef struct IPCMessage
{
    int sender_pid;

    int receiver_pid;

    int message_type;

    size_t size;

    char data[IPC_MESSAGE_DATA_SIZE];

} IPCMessage;


/* ============================================================
 * IPC Queue
 * ============================================================ */

typedef struct IPCQueue
{
    int used;

    int id;

    char name[IPC_QUEUE_NAME_SIZE];

    IPCMessage messages[IPC_QUEUE_CAPACITY];

    size_t head;

    size_t tail;

    size_t count;

    pthread_mutex_t lock;

    pthread_cond_t not_empty;

    pthread_cond_t not_full;

} IPCQueue;


/* ============================================================
 * IPC Manager
 * ============================================================ */

typedef struct IPCManager
{
    IPCQueue queues[IPC_MAX_QUEUES];

    size_t queue_count;

    int next_queue_id;

    pthread_mutex_t lock;

} IPCManager;


/* ============================================================
 * Initialization
 * ============================================================ */

IPCManager *ipc_init(void);

void ipc_shutdown(
    IPCManager *manager
);


/* ============================================================
 * Queue Management
 * ============================================================ */

/*
 * Create a message queue.
 *
 * queue_id receives the generated queue ID.
 */
IPCResult ipc_queue_create(
    IPCManager *manager,
    const char *name,
    int *queue_id
);


/*
 * Destroy an existing queue.
 *
 * The queue must be empty.
 */
IPCResult ipc_queue_destroy(
    IPCManager *manager,
    int queue_id
);


/*
 * Find a queue by name.
 */
int ipc_queue_find(
    IPCManager *manager,
    const char *name
);


/* ============================================================
 * Blocking Operations
 * ============================================================ */

/*
 * Send a message.
 *
 * Blocks while the queue is full.
 */
IPCResult ipc_send(
    IPCManager *manager,
    int queue_id,
    const IPCMessage *message
);


/*
 * Receive a message.
 *
 * Blocks while the queue is empty.
 */
IPCResult ipc_receive(
    IPCManager *manager,
    int queue_id,
    IPCMessage *message
);


/* ============================================================
 * Non-blocking Operations
 * ============================================================ */

IPCResult ipc_try_send(
    IPCManager *manager,
    int queue_id,
    const IPCMessage *message
);


IPCResult ipc_try_receive(
    IPCManager *manager,
    int queue_id,
    IPCMessage *message
);


/* ============================================================
 * Convenience Send
 * ============================================================ */

/*
 * Build and send a message using separate arguments.
 */
IPCResult ipc_send_message(
    IPCManager *manager,
    int queue_id,
    int sender_pid,
    int receiver_pid,
    int message_type,
    const char *data
);


/* ============================================================
 * Queue Information
 * ============================================================ */

size_t ipc_queue_size(
    IPCManager *manager,
    int queue_id
);

size_t ipc_queue_capacity(
    IPCManager *manager,
    int queue_id
);


/*
 * Print all IPC queues.
 */
void ipc_print_status(
    IPCManager *manager
);


/*
 * Convert result code to text.
 */
const char *ipc_result_string(
    IPCResult result
);

#endif /* SPIKE_IPC_H */