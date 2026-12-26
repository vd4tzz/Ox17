#include <kernel/spinlock.h>

#include <arch/cpu.h>
#include <stdint.h>

void spinlock_init(struct spinlock *lock) { lock->locked = 0; }

uint64_t spinlock_lock(struct spinlock *lock)
{
    // Interrupts first: taken the other way round, an interrupt arriving
    // between the two steps could spin on the lock this CPU just took
    uint64_t flags = irq_save();

    // Test and test and set: try the atomic exchange, and while the lock
    // is held only read it. Reads let every waiting CPU keep the cache line
    // shared; repeated exchanges would bounce it between them.
    while (__atomic_exchange_n(&lock->locked, 1, __ATOMIC_ACQUIRE) != 0) {
        while (__atomic_load_n(&lock->locked, __ATOMIC_RELAXED) != 0) {
            cpu_relax();
        }
    }

    return flags;
}

void spinlock_unlock(struct spinlock *lock, uint64_t flags)
{
    // Release: every write made while holding the lock is visible to the
    // CPU that takes it next
    __atomic_store_n(&lock->locked, 0, __ATOMIC_RELEASE);

    irq_restore(flags);
}

void __spinlock_lock(struct spinlock *lock)
{
    while (__atomic_exchange_n(&lock->locked, 1, __ATOMIC_ACQUIRE) != 0) {
        while (__atomic_load_n(&lock->locked, __ATOMIC_RELAXED) != 0) {
            cpu_relax();
        }
    }
}

void __spinlock_unlock(struct spinlock *lock)
{
    __atomic_store_n(&lock->locked, 0, __ATOMIC_RELEASE);
}
