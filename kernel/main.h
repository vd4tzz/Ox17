#pragma once

#include "kernel/page_alloc.h"
#include <stdint.h>

struct init_param {
    unsigned int           cpu_num;
    uint64_t               hhdm_offset;
    struct phys_mem_range *ranges;
    uint64_t               ranges_size;
    uint64_t               physical_base;
};

void kmain_start(const struct init_param *init_param);

void kmain_ap_start(unsigned int id);

[[noreturn]]
void kmain();
