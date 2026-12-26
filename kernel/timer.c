#include "timer.h"

#include <arch/cpu.h>

#include "list.h"
#include "spinlock.h"

#include <stdint.h>

uint64_t tick;

struct list     timer_list;
struct spinlock timer_lock;

void timer_init()
{
    spinlock_init(&timer_lock);
    list_init(&timer_list);
}

static inline uint64_t ms_to_tick(uint64_t ms) { return (ms + 9) / 10; }

void timer_register(struct timer_node *tn, void (*cb)(void *arg), void *arg,
                    uint64_t timeout)
{
    tn->deadline = tick + ms_to_tick(timeout);
    tn->thread   = CURRENT_THREAD;
    tn->cb       = cb;
    tn->arg      = arg;

    uint64_t flags = spinlock_lock(&timer_lock);
    list_add_tail(&timer_list, &tn->node);
    spinlock_unlock(&timer_lock, flags);
}

void timer_tick()
{
    struct timer_node *current;
again:
    uint64_t flags = spinlock_lock(&timer_lock);
    list_for_each_entry(&timer_list, current, node)
    {
        if (tick >= current->deadline) {
            void (*fn)(void *) = current->cb;
            void *arg          = current->arg;

            list_delete(&current->node);
            spinlock_unlock(&timer_lock, flags);

            fn(arg);

            goto again;
        }
    }
    spinlock_unlock(&timer_lock, flags);
}

void timer_clear(struct timer_node *tn)
{
    uint64_t flags = spinlock_lock(&timer_lock);

    if (tn->node.next != nullptr) {
        list_delete(&tn->node);
    }

    spinlock_unlock(&timer_lock, flags);
}
