
#include "kernel/mempool.h"
#include "kernel/page.h"
#include "kernel/page_alloc.h"
#include "spinlock.h"
#include <stdint.h>

static inline size_t chunk_number(struct mempool *mp)
{
    return (PAGE_SIZE << mp->order) / mp->chunksize;
}

int mempool_init(struct mempool *mp, size_t size)
{
    // align up size to multiply of 8
    size = (size + 7) & ~7;

    // min order for request size
    unsigned int order = calculate_order(size);
    if (order > MAX_ORDER)
        return 1;

    // find order such that wasted bytes are small
    size_t       wasted_bytes_min = SIZE_MAX;
    unsigned int order_min        = order;
    while (order <= MAX_ORDER) {
        // bytes = 2^order * 4096
        size_t bytes        = ((size_t)1 << order) << PAGE_SHIFT;
        size_t wasted_bytes = bytes % size;

        if (8 * wasted_bytes <= bytes) {
            order_min = order;
            break;
        }

        if (wasted_bytes < wasted_bytes_min) {
            wasted_bytes_min = wasted_bytes;
            order_min        = order;
        }

        order++;
    }

    mp->chunksize = size;
    mp->order     = order_min;
    spinlock_init(&mp->lock);
    list_init(&mp->slab_list);

    return 0;
}

static inline struct page *head_page(void *ptr, unsigned int order)
{
    size_t pfn      = ptr2phys(ptr) >> PAGE_SHIFT;
    size_t head_pfn = pfn & ~(((size_t)1 << order) - 1);
    return &mem_map[head_pfn];
}

void *mempool_alloc(struct mempool *mp)
{
    uint64_t flags = spinlock_lock(&mp->lock);

    // Allocate new slab
    if (list_empty(&mp->slab_list)) {
        struct page *slab = page_alloc(mp->order);
        if (slab == nullptr) {
            spinlock_unlock(&mp->lock, flags);
            return nullptr;
        }

        size_t cn          = chunk_number(mp);
        slab->freechunk    = page2ptr(slab);
        struct chunk *base = slab->freechunk;
        while (cn != 1) {
            base->next = (void *)((char *)base + mp->chunksize);
            base       = base->next;
            cn--;
        }
        base->next   = nullptr;
        slab->inused = 0;
        for (size_t i = 0; i < ((size_t)1 << mp->order); i++)
            slab[i].mempool = mp;
        list_add(&mp->slab_list, &slab->elem);
    }

    struct page  *slab = list_first_entry(&mp->slab_list, struct page, elem);
    struct chunk *freechunk = slab->freechunk;
    slab->freechunk         = freechunk->next;
    slab->inused++;

    if (slab->freechunk == nullptr) {
        list_delete(&slab->elem);
    }

    spinlock_unlock(&mp->lock, flags);
    return freechunk;
}

void mempool_free(struct mempool *mp, void *ptr)
{
    struct chunk *chunk = ptr;
    uint64_t      flags = spinlock_lock(&mp->lock);

    struct page *slab        = head_page(chunk, mp->order);
    bool         was_deleted = slab->freechunk == nullptr;
    chunk->next              = slab->freechunk;
    slab->freechunk          = chunk;
    slab->inused--;
    if (slab->inused == 0) {
        // Check slab was not deleted before since in case the total chunk in
        // a slab is 1, when allocating, the slab was deleted from
        // mempool's slab list already.
        if (!was_deleted)
            list_delete(&slab->elem);
        page_free(slab);
    } else if (was_deleted) {
        list_add(&mp->slab_list, &slab->elem);
    }

    spinlock_unlock(&mp->lock, flags);
}
