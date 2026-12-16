#pragma once

#include "kprintf.h"

#include <stdint.h>

#define PANIC_NONE UINT32_MAX

#define PANIC(fmt, ...) panic(LOG_ERROR fmt __VA_OPT__(, ) __VA_ARGS__)

extern volatile uint32_t cpu_panic;

static inline bool panicking() { return cpu_panic != PANIC_NONE; }

void panic(const char *fmt, ...);
