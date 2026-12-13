#pragma once

#include <stddef.h>
#include <stdint.h>

#define PAGE_WRITE (1UL << 0)
#define PAGE_EXEC  (1UL << 1)
#define PAGE_USER  (1UL << 2)

typedef struct pagetable *pagetable_t;

pagetable_t pagetable_create();
int  pagetable_map(pagetable_t pt, uintptr_t va, uint64_t pa, size_t size,
                   uint64_t flags);
void pagetable_unmap(pagetable_t pt, uintptr_t va, size_t size);
void pagetable_switch(pagetable_t pt);
