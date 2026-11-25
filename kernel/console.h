#pragma once

#include <stddef.h>

struct console {
    const char *name;
    void (*write)(const char *s, size_t length);
};

bool console_register(const struct console *console);

void console_write(const char *s, size_t length);
