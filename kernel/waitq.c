#include "waitq.h"
#include "arch/cpu.h"
#include "kernel/kprintf.h"
#include "list.h"
#include "scheduler.h"
#include "spinlock.h"
#include "thread.h"
#include "timer.h"
#include <stdint.h>

void waitq_init(struct waitq *wq)
{
    spinlock_init(&wq->lock);
    list_init(&wq->threads);
}

void waitq_sleep(struct waitq *wq, struct spinlock *event_lock)
{
    uint64_t flags = spinlock_lock(&wq->lock);

    list_add_tail(&wq->threads, &CURRENT_THREAD->node);
    __spinlock_unlock(event_lock);
    __spinlock_unlock(&wq->lock);

    scheduler_sleep();
    __spinlock_lock(event_lock);

    irq_restore(flags);
}

static inline void wakeup(struct waitq *wq)
{
    struct thread *thread = list_first_entry(&wq->threads, struct thread, node);
    list_delete(&thread->node);
    scheduler_wakeup(thread);
}

void waitq_wakeup(struct waitq *wq)
{
    uint64_t flags = spinlock_lock(&wq->lock);

    if (!list_empty(&wq->threads))
        wakeup(wq);

    spinlock_unlock(&wq->lock, flags);
}

void waitq_wakeup_all(struct waitq *wq)
{
    uint64_t flags = spinlock_lock(&wq->lock);

    while (!list_empty(&wq->threads))
        wakeup(wq);

    spinlock_unlock(&wq->lock, flags);
}

void waitq_sleep_timeout(struct waitq *wq, struct spinlock *event_lock,
                         uint64_t timeout)
{
    uint64_t flags = spinlock_lock(&wq->lock);

    list_add_tail(&wq->threads, &CURRENT_THREAD->node);
    __spinlock_unlock(event_lock);
    __spinlock_unlock(&wq->lock);

    struct timer_node tn;
    timer_register(&tn, (void (*)(void *))waitq_wakeup_all, wq, timeout);

    scheduler_sleep();
    __spinlock_lock(event_lock);

    timer_clear(&tn);

    irq_restore(flags);
}
