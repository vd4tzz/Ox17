#include "mutex.h"
#include "kernel/spinlock.h"
#include "kernel/waitq.h"
#include <arch/cpu.h>
#include <stdint.h>

void mutex_init(struct mutex *mtx)
{
    spinlock_init(&mtx->l);
    mtx->owner = nullptr;
    waitq_init(&mtx->wq);
}

void mutex_lock(struct mutex *mtx)
{
    uint64_t flags = spinlock_lock(&mtx->l);

    while (mtx->owner != nullptr) {
        waitq_sleep(&mtx->wq, &mtx->l);
    }
    mtx->owner = CURRENT_THREAD;

    spinlock_unlock(&mtx->l, flags);
}

void mutex_unlock(struct mutex *mtx)
{
    uint64_t flags = spinlock_lock(&mtx->l);

    mtx->owner = nullptr;
    waitq_wakeup(&mtx->wq);

    spinlock_unlock(&mtx->l, flags);
}
