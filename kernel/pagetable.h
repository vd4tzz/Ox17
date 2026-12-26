#pragma once

#include <stddef.h>
#include <stdint.h>

#define PAGE_WRITE (1UL << 0)
#define PAGE_EXEC  (1UL << 1)
#define PAGE_USER  (1UL << 2)

typedef struct pagetable *pagetable_t;
typedef uint64_t          pte_t;

extern pagetable_t kernel_pagetable;

pagetable_t pagetable_create();
void        pagetable_destroy(pagetable_t pt);
int      pagetable_map(pagetable_t pt, uintptr_t va, uint64_t pa, size_t size,
                       uint64_t flags);
void     pagetable_map_kernel(pagetable_t pt);
void     pagetable_unmap(pagetable_t pt, uintptr_t va, size_t size);
void     pagetable_switch(pagetable_t pt);
uint64_t pagetable_translate(pagetable_t pt, uintptr_t va);
