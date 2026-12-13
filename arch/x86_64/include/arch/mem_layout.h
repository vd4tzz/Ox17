#pragma once

#include <stdint.h>

extern uintptr_t hhdm_offset;

static inline void hhdm_init(uintptr_t addr) { hhdm_offset = addr; }

static inline uint64_t  virt2phys(uintptr_t va) { return va - hhdm_offset; }
static inline uintptr_t phys2virt(uint64_t pa) { return pa + hhdm_offset; }

static inline uint64_t ptr2phys(void *ptr) { return virt2phys((uintptr_t)ptr); }
static inline void    *phys2ptr(uint64_t pa) { return (void *)phys2virt(pa); }
