#pragma once

#include "spinlock.h"
#include "waitq.h"

struct mutex {
    struct spinlock l;
    struct thread  *owner;
    struct waitq    wq;
};

void mutex_init(struct mutex *mtx);
void mutex_lock(struct mutex *mtx);
void mutex_unlock(struct mutex *mtx);
