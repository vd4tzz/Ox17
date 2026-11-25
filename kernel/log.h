#pragma once

#include <stddef.h>

/*
 * Level of a message, from the most to the least important. A message is
 * sent to the consoles only when its level is at most log_threshold.
 */
enum log_level {
    LOG_LEVEL_ERROR = 0,
    LOG_LEVEL_WARN  = 1,
    LOG_LEVEL_INFO  = 2,
    LOG_LEVEL_DEBUG = 3,
};

// extern enum log_level log_threshold;

void log_write(enum log_level level, const char *s, size_t length);

size_t log_read(char *buf, size_t size);
