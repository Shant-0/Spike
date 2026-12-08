#include "logger.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include <pthread.h>

static FILE *log_file = NULL;
static pthread_mutex_t logger_lock = PTHREAD_MUTEX_INITIALIZER;
static int logger_initialized = 0;
static int console_enabled = 1;

static const char *level_to_string(LogLevel level)
{
    switch (level) {
        case LOG_INFO: return "INFO";
        case LOG_WARN: return "WARNING";
        case LOG_ERROR: return "ERROR";
        default: return "UNKNOWN";
    }
}

static void timestamp(char *buffer, size_t size)
{
    time_t now = time(NULL);
    struct tm tm_value;
    if (buffer == NULL || size == 0) return;
    if (now == (time_t)-1 || localtime_r(&now, &tm_value) == NULL) {
        snprintf(buffer, size, "0000-00-00 00:00:00");
        return;
    }
    if (strftime(buffer, size, "%Y-%m-%d %H:%M:%S", &tm_value) == 0)
        snprintf(buffer, size, "0000-00-00 00:00:00");
}

int logger_init(void)
{
    pthread_mutex_lock(&logger_lock);
    if (logger_initialized) {
        pthread_mutex_unlock(&logger_lock);
        return 0;
    }
    log_file = fopen(LOG_FILE_PATH, "a");
    if (log_file == NULL) {
        pthread_mutex_unlock(&logger_lock);
        fprintf(stderr, "[LOGGER ERROR] Could not open %s\n", LOG_FILE_PATH);
        return -1;
    }
    fprintf(log_file, "\n------------------------------------------------------------\n");
    fprintf(log_file, "Spike logger started.\n");
    fprintf(log_file, "------------------------------------------------------------\n");
    fflush(log_file);
    logger_initialized = 1;
    pthread_mutex_unlock(&logger_lock);
    return 0;
}

void logger_close(void)
{
    pthread_mutex_lock(&logger_lock);
    if (!logger_initialized) {
        pthread_mutex_unlock(&logger_lock);
        return;
    }
    if (log_file != NULL) {
        fprintf(log_file, "Spike logger stopped.\n");
        fprintf(log_file, "------------------------------------------------------------\n");
        fflush(log_file);
        fclose(log_file);
        log_file = NULL;
    }
    logger_initialized = 0;
    pthread_mutex_unlock(&logger_lock);
}

void logger_log(LogLevel level, const char *format, ...)
{
    char message[LOGGER_MESSAGE_LENGTH];
    char timebuf[32];
    va_list args;
    if (format == NULL) return;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    timestamp(timebuf, sizeof(timebuf));
    pthread_mutex_lock(&logger_lock);
    if (log_file != NULL) {
        fprintf(log_file, "[%s] [%s] %s\n", timebuf, level_to_string(level), message);
        fflush(log_file);
    }
    if (console_enabled) {
        FILE *out = (level == LOG_ERROR) ? stderr : stdout;
        fprintf(out, "[%s] [%s] %s\n", timebuf, level_to_string(level), message);
        fflush(out);
    }
    pthread_mutex_unlock(&logger_lock);
}

void log_info(const char *message) { logger_log(LOG_INFO, "%s", message ? message : ""); }
void log_warning(const char *message) { logger_log(LOG_WARN, "%s", message ? message : ""); }
void log_error(const char *message) { logger_log(LOG_ERROR, "%s", message ? message : ""); }

void logger_set_console(int enabled)
{
    pthread_mutex_lock(&logger_lock);
    console_enabled = enabled ? 1 : 0;
    pthread_mutex_unlock(&logger_lock);
}

int logger_is_initialized(void)
{
    int value;
    pthread_mutex_lock(&logger_lock);
    value = logger_initialized;
    pthread_mutex_unlock(&logger_lock);
    return value;
}
