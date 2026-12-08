#ifndef SPIKE_LOGGER_H
#define SPIKE_LOGGER_H

#include <stddef.h>
#include "config.h"

#define LOGGER_MESSAGE_LENGTH MAX_LOG_LINE

typedef enum
{
    LOG_INFO = 0,
    LOG_WARN,
    LOG_ERROR
} LogLevel;

int logger_init(void);
void logger_close(void);
void logger_log(LogLevel level, const char *format, ...);
void log_info(const char *message);
void log_warning(const char *message);
void log_error(const char *message);
void logger_set_console(int enabled);
int logger_is_initialized(void);

#endif
