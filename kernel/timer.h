#pragma once

#include "list.h"

#include <stdint.h>

extern uint64_t tick;

struct timer_node {
    list_elem      node;
    uint64_t       deadline;
    struct thread *thread;
    void (*cb)(void *arg);
    void *arg;
};

void timer_init();
void timer_tick();
void timer_register(struct timer_node *tn, void (*cb)(void *), void *arg,
                    uint64_t timeout);
void timer_clear(struct timer_node *tn);
