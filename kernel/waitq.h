#pragma once

#include "list.h"
#include "spinlock.h"

struct waitq {
    struct spinlock lock;
    struct list     threads;
};

void waitq_init(struct waitq *wq);
void waitq_sleep(struct waitq *wq, struct spinlock *l);
void waitq_wakeup(struct waitq *wq);
void waitq_wakeup_all(struct waitq *wq);
void waitq_sleep_timeout(struct waitq *wq, struct spinlock *event_lock,
                         uint64_t timeout);
