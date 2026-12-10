#pragma once

#include "arch/mem_layout.h"
#include "kernel/page.h"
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

void         page_alloc_init(struct phys_mem_range *ranges, uint64_t size);
struct page *page_alloc(unsigned int order);
void         page_free(struct page *p);

extern struct page *mem_map;

static inline uint64_t page_align_up(uint64_t addr)
{
    return (addr + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
}
static inline uint64_t page_align_down(uint64_t addr)
{
    return addr & ~(PAGE_SIZE - 1);
}

static inline void *page_alloc_ptr(unsigned int order)
{
    struct page *p = page_alloc(order);
    if (p == nullptr) {
        return nullptr;
    }
    return (void *)phys2virt((p - mem_map) * PAGE_SIZE);
}

static inline void page_free_ptr(void *ptr)
{
    struct page *p = &mem_map[virt2phys((uintptr_t)ptr) / PAGE_SIZE];
    page_free(p);
}
