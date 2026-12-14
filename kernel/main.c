#include <kernel/main.h>

#include "arch/mem_layout.h"
#include "kernel/kmalloc.h"
#include "kernel/kprintf.h"
#include "kernel/page_alloc.h"
#include "pagetable.h"
#include <arch/cpu.h>
#include <drivers/serial.h>
#include <stdint.h>

extern char __image_start[];
extern char __text_start[];
extern char __rodata_start[];
extern char __data_start[];
extern char __image_end[];

unsigned int cpu_num;
pagetable_t  kernel_pagetable;
uint64_t     kernel_physical_base;

static inline void map_kernel_part(char *start, char *end, uint64_t flags)
{
    uintptr_t va = (uintptr_t)start;
    uint64_t  pa = va - (uintptr_t)__image_start + kernel_physical_base;

    if (pagetable_map(kernel_pagetable, va, pa, end - start, flags) != 0) {
        cpu_halt();
    }
}

void map_kernel_image()
{
    map_kernel_part(__image_start, __text_start, 0);
    map_kernel_part(__text_start, __rodata_start, PAGE_EXEC);
    map_kernel_part(__rodata_start, __data_start, 0);
    map_kernel_part(__data_start, __image_end, PAGE_WRITE);
}

void map_hhdm(struct phys_mem_range *ranges, size_t size)
{

    for (size_t i = 0; i < size; i++) {
        uintptr_t va = phys2virt(ranges[i].base);
        pagetable_map(kernel_pagetable, va, ranges[i].base, ranges[i].length,
                      PAGE_WRITE);
    }
}

void kmain_start(const struct init_param *init_param)
{
    cpu_init();

    if (serial_init()) {
        console_register(&serial_console);
    }

    cpu_num = init_param->cpu_num;

    hhdm_init(init_param->hhdm_offset);
    kprintf("hhdm:%lx\n", hhdm_offset);
    page_alloc_init(init_param->ranges, init_param->ranges_size);
    if (kmalloc_init() != 0) {
        cpu_halt();
    }

    kernel_physical_base = init_param->physical_base;
    kernel_pagetable     = pagetable_create();
    if (kernel_pagetable == nullptr) {
        cpu_halt();
    }

    map_kernel_image();
    map_hhdm(init_param->ranges, init_param->ranges_size);
    pagetable_switch(kernel_pagetable);
}

void kmain_ap_start(unsigned int id)
{
    cpu_ap_init(id);
    pagetable_switch(kernel_pagetable);
}

void kmain()
{
    kprintf("kmain\n");
    cpu_idle();
}
