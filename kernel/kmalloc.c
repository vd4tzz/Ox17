#include "kmalloc.h"
#include "mempool.h"
#include "page_alloc.h"
#include <stddef.h>

#define KMALLOC_MEMPOOL_SIZE 9

// mempools have size is power of 2 from 8: {8, 16, 32, ..., 2048}
static struct mempool kmalloc_mempool[KMALLOC_MEMPOOL_SIZE];

int kmalloc_init()
{
    for (int i = 3; i <= 11; i++) {
        int res = mempool_init(&kmalloc_mempool[i - 3], (size_t)1 << i);
        if (res != 0)
            return res;
    }
    return 0;
}

void *kmalloc(size_t size)
{
    if (size == 0)
        return nullptr;

    if (size > 2048) {
        unsigned int order = calculate_order(size);
        struct page *p     = page_alloc(order);
        if (p == nullptr)
            return nullptr;
        p->mempool = nullptr;
        return page2ptr(p);
    }

    int k = size <= 8 ? 3 : 64 - __builtin_clzll(size - 1);
    return mempool_alloc(&kmalloc_mempool[k - 3]);
}

void kfree(void *ptr)
{
    if (ptr == nullptr)
        return;

    struct page *p = ptr2page(ptr);
    if (p->mempool == nullptr)
        page_free(p);
    else
        mempool_free(p->mempool, ptr);
}
