#pragma once

#include <stdarg.h>
#include <stddef.h>

/* First byte of a level prefix: a control character no text starts with */
#define LOG_MARKER "\001"

/*
 * Level prefixes. Put one at the start of a printf() format to give that
 * message its level: printf(LOG_ERROR "no memory\n"). A format without a
 * prefix has the level LOG_LEVEL_INFO.
 *
 * The digit is the value of the matching enum log_level.
 */
#define LOG_ERROR LOG_MARKER "0"
#define LOG_WARN  LOG_MARKER "1"
#define LOG_INFO  LOG_MARKER "2"
#define LOG_DEBUG LOG_MARKER "3"

int vsnprintf(char *buf, size_t size, const char *fmt, va_list args);

int vkprintf(const char *fmt, va_list args);

int kprintf(const char *fmt, ...);
