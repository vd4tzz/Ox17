#pragma once

#include "kernel/list.h"
#include "kernel/spinlock.h"
#include <stddef.h>

struct mempool {
    struct spinlock lock;
    struct list     slab_list;
    unsigned int    order;
    size_t          chunksize;
};

int   mempool_init(struct mempool *mp, size_t size);
void *mempool_alloc(struct mempool *mp);
void  mempool_free(struct mempool *mp, void *ptr);
