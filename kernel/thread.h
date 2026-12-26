#pragma once

#include "kernel/list.h"
#include <arch/context.h>
#include <stdint.h>

#define STACK_SIZE 16384

enum tdstate {
    RUNNING,
    READY,
    SLEEP,
    ZOMBIE,
};

struct process;

struct thread {
    context_t    ctx;
    void        *stack;
    enum tdstate state;
    uint64_t     quantum;
    uint8_t      on_cpu;
    list_elem    node;

    struct process *process;
};

struct thread *thread_alloc(void);
struct thread *thread_create(void (*fn)(void *arg), void *arg);
void           thread_exit();
void           thread_destroy(struct thread *thread);
