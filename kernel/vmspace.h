#pragma once

#include "list.h"
#include "pagetable.h"
#include <stddef.h>
#include <stdint.h>

struct region {
    uintptr_t start;
    uintptr_t end;
    uint64_t  flags;
    list_elem node;
};

struct vmspace {
    struct list regions;
    pagetable_t pagetable;
};

struct vmspace *vmspace_create(void);
struct vmspace *vmspace_copy(struct vmspace *src);
void            vmspace_destroy(struct vmspace *vm);
int             vmspace_map(struct vmspace *vm, uintptr_t va, size_t size,
                            uint64_t flags);
