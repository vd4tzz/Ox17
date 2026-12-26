#include "vmspace.h"
#include "arch/mem_layout.h"
#include "kernel/list.h"
#include "kernel/page_alloc.h"
#include "kernel/pagetable.h"
#include "kmalloc.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>

struct vmspace *vmspace_create(void)
{
    struct vmspace *vm = kmalloc(sizeof(struct vmspace));
    if (vm == nullptr)
        return nullptr;

    vm->pagetable = pagetable_create();
    if (vm->pagetable == nullptr) {
        kfree(vm);
        return nullptr;
    }

    pagetable_map_kernel(vm->pagetable);
    list_init(&vm->regions);

    return vm;
}

void vmspace_destroy(struct vmspace *vm)
{
    while (!list_empty(&vm->regions)) {
        struct region *reg
            = list_first_entry(&vm->regions, struct region, node);

        for (uintptr_t va = reg->start; va < reg->end; va += 4096) {
            uint64_t pa = pagetable_translate(vm->pagetable, va);
            page_free_ptr(phys2ptr(pa));
        }

        list_delete(&reg->node);
        kfree(reg);
    }

    pagetable_destroy(vm->pagetable);
    kfree(vm);
}

int vmspace_map(struct vmspace *vm, uintptr_t va, size_t size, uint64_t flags)
{
    uint64_t end;

    end  = page_align_up(va + size);
    va   = page_align_down(va);
    size = end - va;

    struct region *reg;
    list_for_each_entry(&vm->regions, reg, node)
    {
        if (!(end <= reg->start || va >= reg->end)) {
            return !0;
        }
    }

    reg = kmalloc(sizeof(struct region));
    if (reg == nullptr)
        return !0;

    reg->start = va;
    reg->end   = end;
    reg->flags = flags;

    bool fail = false;
    while (va < end) {
        void *page = page_alloc_ptr(0);
        if (page == nullptr) {
            fail = true;
            break;
        }
        memset(page, 0, 4096);

        uint64_t pa = ptr2phys(page);
        if (pagetable_map(vm->pagetable, va, pa, 4096, flags) != 0) {
            page_free_ptr(page);
            fail = true;
            break;
        }
        va += 4096;
    }

    uintptr_t base = reg->start;
    if (fail) {
        while (base < va) {
            uint64_t pa = pagetable_translate(vm->pagetable, base);
            pagetable_unmap(vm->pagetable, base, 4096);
            page_free_ptr(phys2ptr(pa));
            base += 4096;
        }
        kfree(reg);

        return !0;
    }

    list_add_tail(&vm->regions, &reg->node);

    return 0;
}

struct vmspace *vmspace_copy(struct vmspace *src)
{
    struct vmspace *vm_copy = vmspace_create();
    if (vm_copy == nullptr)
        return nullptr;

    struct region *reg;
    list_for_each_entry(&src->regions, reg, node)
    {
        size_t size = reg->end - reg->start;
        if (vmspace_map(vm_copy, reg->start, size, reg->flags) != 0) {
            vmspace_destroy(vm_copy);
            return nullptr;
        }

        for (uintptr_t va = reg->start; va < reg->end; va += 4096) {
            uint64_t from = pagetable_translate(src->pagetable, va);
            uint64_t to   = pagetable_translate(vm_copy->pagetable, va);
            memcpy(phys2ptr(to), phys2ptr(from), 4096);
        }
    }

    return vm_copy;
}
