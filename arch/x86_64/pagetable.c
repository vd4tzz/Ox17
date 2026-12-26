#include <arch/mem_layout.h>

#include <kernel/page_alloc.h>
#include <kernel/pagetable.h>

#include "instruction.h"

#include <stddef.h>
#include <stdint.h>

#define PTE_P   (1UL << 0)  // Present
#define PTE_RW  (1UL << 1)  // Read/Write
#define PTE_US  (1UL << 2)  // User/Supervisor
#define PTE_PWT (1UL << 3)  // Page-level Write-Through
#define PTE_PCD (1UL << 4)  // Page-level Cache Disable
#define PTE_A   (1UL << 5)  // Accessed
#define PTE_D   (1UL << 6)  // Dirty
#define PTE_PS  (1UL << 7)  // Page size
#define PTE_PAT (1UL << 7)  // Page Attribute Table, only in Page Table
#define PTE_G   (1UL << 8)  // Global, only in an entry that maps a page
#define PTE_XD  (1UL << 63) // Execute Disable

#define PTE_ADDR_MASK 0x000FFFFFFFFFF000UL

#define PTE_PADDR(pte) ((pte) & PTE_ADDR_MASK)

#define PAGE_L0_SIZE 4096

#define FOO_ERR 1

typedef uint64_t pte_t;

struct pagetable {
    pte_t entries[512];
};

static inline int table_idx(int level, uint64_t va)
{
    return va >> (12 + 9 * level) & 0x1FF;
}

static inline void zero_table(pagetable_t table)
{
    for (int i = 0; i < 512; i++) {
        table->entries[i] = 0;
    }
}

static uint64_t pte_flags(uint64_t flags)
{
    uint64_t pte = 0;

    if (flags & PAGE_WRITE)
        pte |= PTE_RW;
    if (flags & PAGE_USER)
        pte |= PTE_US;
    if ((flags & PAGE_EXEC) == 0)
        pte |= PTE_XD;

    return pte;
}

pte_t *walk(pagetable_t pt, uintptr_t va, bool alloc)
{
    for (int level = 3; level > 0; level--) {
        pte_t *pte = &pt->entries[table_idx(level, va)];
        if ((*pte & PTE_P) == 0) {
            if (!alloc)
                return nullptr;

            pagetable_t new_table = page_alloc_ptr(0);
            if (new_table == nullptr)
                return nullptr;
            zero_table(new_table);
            *pte = ptr2phys(new_table) | PTE_P | PTE_RW | PTE_US;
        }
        pt = phys2ptr((PTE_PADDR(*pte)));
    }

    return &pt->entries[table_idx(0, va)];
}

pagetable_t pagetable_create()
{
    pagetable_t pt = page_alloc_ptr(0);
    if (pt == nullptr)
        return nullptr;

    zero_table(pt);
    return pt;
}

void pagetable_destroy(pagetable_t pt)
{
    for (int i = 0; i < 256; i++) {
        if ((pt->entries[i] & PTE_P) == 0)
            continue;

        pagetable_t lv2 = phys2ptr(PTE_PADDR(pt->entries[i]));
        for (int j = 0; j < 512; j++) {
            if ((lv2->entries[j] & PTE_P) == 0)
                continue;

            pagetable_t lv1 = phys2ptr(PTE_PADDR(lv2->entries[j]));
            for (int k = 0; k < 512; k++) {
                if (lv1->entries[k] & PTE_P)
                    page_free_ptr(phys2ptr(PTE_PADDR(lv1->entries[k])));
            }
            page_free_ptr(lv1);
        }
        page_free_ptr(lv2);
    }
    page_free_ptr(pt);
}

void pagetable_map_kernel(pagetable_t pt)
{
    for (int i = 256; i < 512; i++)
        pt->entries[i] = kernel_pagetable->entries[i];
}

int pagetable_map(pagetable_t pt, uintptr_t va, uint64_t pa, size_t size,
                  uint64_t flags)
{
    flags = pte_flags(flags);

    for (size_t s = 0; s < size; s += PAGE_L0_SIZE) {
        pte_t *pte = walk(pt, va, true);
        if (pte == nullptr) {
            for (size_t r = 0; r < s; r += PAGE_L0_SIZE) {
                va -= PAGE_L0_SIZE;
                pte  = walk(pt, va, false);
                *pte = 0;
                invlpg(va);
            }
            return FOO_ERR;
        }
        *pte = pa | PTE_P | flags;

        va += PAGE_L0_SIZE;
        pa += PAGE_L0_SIZE;
    }

    return 0;
}

void pagetable_unmap(pagetable_t pt, uintptr_t va, size_t size)
{
    for (size_t s = 0; s < size; s += PAGE_L0_SIZE) {
        pte_t *pte = walk(pt, va, false);
        *pte       = 0;
        invlpg(va);
        va += PAGE_L0_SIZE;
    }
}

void pagetable_switch(pagetable_t pt) { write_cr3(ptr2phys(pt)); }

uint64_t pagetable_translate(pagetable_t pt, uintptr_t va)
{
    pte_t *pte = walk(pt, va, false);
    return pte == nullptr ? 0 : PTE_PADDR(*pte);
}
