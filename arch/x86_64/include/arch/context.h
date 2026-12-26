#pragma once

#include <stdint.h>

typedef struct context {
    uint64_t rbx;
    uint64_t rbp;
    uint64_t r12;
    uint64_t r13;
    uint64_t r14;
    uint64_t r15;
    uint64_t rsp;
} context_t;

void context_init(context_t *ctx, void (*fn)(void *arg), void *arg,
                  uint64_t stack_top);

void context_fork_init(context_t *child, uint64_t child_stack_top,
                       uint64_t parent_stack_top);

void context_switch(context_t *old, context_t *new);
