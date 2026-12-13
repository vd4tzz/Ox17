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

static inline void *page_alloc_ptr(unsigned int order)
{
    struct page *p = page_alloc(order);
    if (p == nullptr) {
        return nullptr;
    }
    return page2ptr(p);
}

static inline void page_free_ptr(void *ptr)
{
    struct page *p = &mem_map[ptr2phys(ptr) >> PAGE_SHIFT];
    page_free(p);
}
