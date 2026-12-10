#pragma once

#include <stdint.h>

extern uintptr_t hhdm_offset;

static inline void hhdm_init(uintptr_t addr) { hhdm_offset = addr; }

static inline uintptr_t virt2phys(uintptr_t va) { return va - hhdm_offset; }
static inline uintptr_t phys2virt(uintptr_t pa) { return (pa + hhdm_offset); }

static inline uintptr_t ptr2phys(void *ptr)
{
    return virt2phys((uintptr_t)ptr);
}
static inline void *phys2ptr(uintptr_t pa) { return (void *)phys2virt(pa); }
