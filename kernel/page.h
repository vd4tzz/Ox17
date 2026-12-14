#pragma once

#include "kernel/list.h"
#include <stdint.h>

#define PAGE_SIZE  4096UL
#define PAGE_SHIFT 12

struct chunk {
    struct chunk *next;
};

struct page {
    unsigned int order;
    unsigned int refcount;
    list_elem    elem;

    struct mempool *mempool;
    struct chunk   *freechunk;
    unsigned int    inused;
};
