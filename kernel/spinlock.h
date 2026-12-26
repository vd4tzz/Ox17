#pragma once

#include <stdint.h>

struct spinlock {
    uint32_t locked; /* 0 = free, 1 = held */
};

void spinlock_init(struct spinlock *lock);

/*
 * Disable interrupts, then take `lock`.
 *
 * Returns the interrupt state to hand back to spinlock_unlock().
 */
uint64_t spinlock_lock(struct spinlock *lock);

/* Release `lock`, then restore the interrupt state saved by spinlock_lock() */
void spinlock_unlock(struct spinlock *lock, uint64_t flags);

void __spinlock_lock(struct spinlock *lock);
void __spinlock_unlock(struct spinlock *lock);
