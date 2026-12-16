#include "page_alloc.h"
#include "arch/mem_layout.h"
#include "kernel/list.h"
#include "kernel/panic.h"
#include "kernel/spinlock.h"
#include "page.h"
#include <limits.h>
#include <stdint.h>

struct page           *mem_map;
static size_t          num_pages;
static struct list     freelists[MAX_ORDER + 1];
static struct spinlock page_alloc_lock;

static inline size_t       pa2pfn(uint64_t addr) { return addr >> PAGE_SHIFT; }
static inline size_t       page2pfn(struct page *p) { return p - mem_map; }
static inline struct page *pfn2page(size_t pfn) { return mem_map + pfn; }

void page_alloc_init(struct phys_mem_range *ranges, size_t size)
{
    // Initialize the free lists
    for (unsigned int order = 0; order <= MAX_ORDER; order++) {
        list_init(&freelists[order]);
    }

    // Set num_pages to the highest number of page frames
    // Find the largest range, which can hold mem_map
    uint64_t largest_range_start = 0;
    uint64_t largest_range_end   = 0;
    for (size_t i = 0; i < size; i++) {
        uint64_t start   = page_align_up(ranges[i].base);
        uint64_t end     = page_align_down(ranges[i].base + ranges[i].length);
        size_t   end_pfn = pa2pfn(end);

        if (end < start)
            continue;

        if (end_pfn > num_pages) {
            num_pages = end_pfn;
        }

        if (ranges[i].type != PHYS_MEM_USABLE)
            continue;

        // Greater than or equal keeps the highest of equally large ranges
        if (end - start >= largest_range_end - largest_range_start) {
            largest_range_start = start;
            largest_range_end   = end;
        }
    }
    size_t mem_map_size = page_align_up(num_pages * sizeof(struct page));
    if (largest_range_end - largest_range_start < mem_map_size) {
        PANIC("Do not enough memory for memmap");
    }
    uint64_t mem_map_start = largest_range_end - mem_map_size;
    mem_map                = phys2ptr(mem_map_start);

    // Mark every page as in use. No real order equals UINT_MAX, so
    // page_free() never merges a block with these pages
    for (size_t pfn = 0; pfn < num_pages; pfn++) {
        pfn2page(pfn)->order = UINT_MAX;
    }

    for (size_t i = 0; i < size; i++) {
        if (ranges[i].type != PHYS_MEM_USABLE) {
            continue;
        }

        uint64_t start = page_align_up(ranges[i].base);
        uint64_t end   = page_align_down(ranges[i].base + ranges[i].length);

        if (end <= start) {
            continue;
        }

        if (start <= mem_map_start && mem_map_start < end) {
            end = mem_map_start;
        }

        size_t pfn     = pa2pfn(start);
        size_t end_pfn = pa2pfn(end);
        while (pfn < end_pfn) {
            unsigned int align_order
                = pfn != 0 ? __builtin_ctzll(pfn) : MAX_ORDER;
            unsigned int fit_order = 63 - __builtin_clzll(end_pfn - pfn);

            unsigned int order = MAX_ORDER;
            if (align_order < order) {
                order = align_order;
            }
            if (fit_order < order) {
                order = fit_order;
            }

            struct page *p = pfn2page(pfn);
            p->order       = order;
            page_free(p);
            pfn += 1UL << order;
        }
    }
}

struct page *page_alloc(unsigned int order)
{
    if (order > MAX_ORDER)
        return nullptr;

    uint64_t flags = spinlock_lock(&page_alloc_lock);

    // Find the smallest free block that is large enough
    unsigned int cur_ord = order;
    while (cur_ord <= MAX_ORDER && list_empty(&freelists[cur_ord])) {
        cur_ord++;
    }

    if (cur_ord > MAX_ORDER) {
        spinlock_unlock(&page_alloc_lock, flags);
        return nullptr;
    }

    struct page *p = list_first_entry(&freelists[cur_ord], struct page, elem);
    p->order       = order;
    p->refcount    = 1;
    list_delete(&p->elem);

    // Split the block, keeping the lower half and returning the upper half
    // to its free list
    while (cur_ord-- > order) {
        struct page *buddy = p + (1UL << cur_ord);
        buddy->order       = cur_ord;
        list_add(&freelists[cur_ord], &buddy->elem);
    }

    spinlock_unlock(&page_alloc_lock, flags);
    return p;
}

void page_free(struct page *p)
{
    uint64_t flags = spinlock_lock(&page_alloc_lock);

    unsigned int cur_ord = p->order;
    size_t       pfn     = page2pfn(p);
    p->refcount          = 0;

    while (cur_ord < MAX_ORDER) {
        size_t buddy_pfn = pfn ^ (1UL << cur_ord);
        if (buddy_pfn >= num_pages) {
            break;
        }

        struct page *buddy = pfn2page(buddy_pfn);
        if (!(buddy->order == cur_ord && buddy->refcount == 0)) {
            break;
        }

        list_delete(&buddy->elem);
        if (pfn > buddy_pfn) {
            pfn = buddy_pfn;
            p   = buddy;
        }

        cur_ord++;
    }

    p->order = cur_ord;
    list_add(&freelists[cur_ord], &p->elem);

    spinlock_unlock(&page_alloc_lock, flags);
}
