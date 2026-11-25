#pragma once

#include <kernel/console.h>
#include <stddef.h>

bool serial_init();

void serial_putc(char c);

void serial_write(const char *s, size_t length);

extern const struct console serial_console;
