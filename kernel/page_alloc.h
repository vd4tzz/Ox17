#pragma once

#include "arch/mem_layout.h"
#include "kernel/page.h"
#include <stddef.h>
#include <stdint.h>

// Largest block is 2^MAX_ORDER pages (4 MiB)
#define MAX_ORDER 10

struct page;

enum phys_mem_type {
    PHYS_MEM_USABLE,
    PHYS_MEM_BOOTLOADER_RECLAIMABLE,
};

struct phys_mem_range {
    uint64_t           base;
    uint64_t           length;
    enum phys_mem_type type;
};

void         page_alloc_init(struct phys_mem_range *ranges, size_t size);
struct page *page_alloc(unsigned int order);
void         page_free(struct page *p);

extern struct page *mem_map;

static inline uint64_t page_align_up(uint64_t addr)
{
    return (addr + PAGE_SIZE - 1) & ~((uint64_t)PAGE_SIZE - 1);
}

static inline uint64_t page_align_down(uint64_t addr)
{
    return addr & ~((uint64_t)PAGE_SIZE - 1);
}

static inline void *page2ptr(struct page *p)
{
    return phys2ptr((uint64_t)(p - mem_map) << PAGE_SHIFT);
}

static inline struct page *ptr2page(void *ptr)
{
    return &mem_map[ptr2phys(ptr) >> PAGE_SHIFT];
}

static inline void *page_alloc_ptr(unsigned int order)
{
    struct page *p = page_alloc(order);
    if (p == nullptr) {
        return nullptr;
    }
    return page2ptr(p);
}

static inline void page_free_ptr(void *ptr) { page_free(ptr2page(ptr)); }

static inline unsigned int calculate_order(size_t size)
{
    // Call n is the number of page that is smallest enough cover the size.
    // 2^order = n  =>  order = log2(n)
    // Since order must be an integer, the result of log2(n) must be round up.
    // To achieve that, we can get the number of bit of n is k. From k we can
    // derive 2^k > n (2^k has k + 1 bit, n has k bit).
    // We see that 2^k is the smallest power of 2 number larger than n. So 2^k
    // is the result. But if n is already a power of 2, n = 2^(k-1) is enough
    // and 2^k is twice too big. Using n - 1 instead of n fixes it: when n is a
    // power of 2, n - 1 has k - 1 bit, otherwise n - 1 still has k bit.
    //
    // To get n - 1 pages
    // we can derive from (size - 1) / PAGE SIZE since:
    //  - size / PAGE_SIZE get n pages if size is multiply of PAGE_SIZE
    //  - size / PAGE_SIZE get n - 1 pages if size is not multiply of PAGE_SIZE
    // Using size - 1 make both cases get n - 1 pages.

    if (size <= PAGE_SIZE)
        return 0;
    return 64 - __builtin_clzll((size - 1) >> PAGE_SHIFT);
}
