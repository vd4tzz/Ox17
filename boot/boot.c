#include "kernel/kprintf.h"
#include "kernel/page_alloc.h"
#include "limine.h"

#include <arch/cpu.h>
#include <kernel/main.h>
#include <stddef.h>
#include <stdint.h>

[[gnu::used, gnu::section(".limine_requests_start")]]
static volatile uint64_t limine_requests_start[] = LIMINE_REQUESTS_START_MARKER;

[[gnu::used, gnu::section(".limine_requests")]]
static volatile uint64_t limine_base_revision[] = LIMINE_BASE_REVISION(6);

[[gnu::used, gnu::section(".limine_requests")]]
static volatile struct limine_mp_request mp_request = {
    .id       = LIMINE_MP_REQUEST_ID,
    .revision = 0,
    // Enable x2APIC on every CPU if the machine has it; the kernel checks
    // and enables it itself as well
    .flags = LIMINE_MP_REQUEST_X86_64_X2APIC,
};

[[gnu::used, gnu::section(".limine_requests")]]
static volatile struct limine_memmap_request memmap_request = {
    .id = LIMINE_MEMMAP_REQUEST_ID,
};

[[gnu::used, gnu::section(".limine_requests")]]
static volatile struct limine_hhdm_request hhdm_request = {
    .id = LIMINE_HHDM_REQUEST_ID,
};

[[gnu::used, gnu::section(".limine_requests")]]
static volatile struct limine_executable_address_request exe_addr = {
    .id = LIMINE_EXECUTABLE_ADDRESS_REQUEST_ID,
};

[[gnu::used, gnu::section(".limine_requests_end")]]
static volatile uint64_t limine_requests_end[] = LIMINE_REQUESTS_END_MARKER;

/* ------------------------------------------- */
// Below symbols must be synchronized with entry.S

#define BOOT_STACK_SIZE 16384
#define AP_STACK_ORDER  2

[[gnu::aligned(16)]]
char boot_stack_end[BOOT_STACK_SIZE];

char *const boot_stack_base = boot_stack_end + BOOT_STACK_SIZE;

uint64_t ap_stack_base[MAX_CPUS];

void ap_start(struct limine_mp_info *info);

/* ------------------------------------------- */

void ap_entry(struct limine_mp_info *info)
{
    kmain_ap_start((unsigned int)info->extra_argument);
    kmain();
}

static void aps_start()
{
    struct limine_mp_response *response = mp_request.response;

    // No response: Limine found no other CPU or does not support MP
    if (response == nullptr) {
        return;
    }

    unsigned int id = 1;
    for (uint64_t i = 0; i < response->cpu_count && id < MAX_CPUS; i++) {
        struct limine_mp_info *info = response->cpus[i];

        if (info->lapic_id == response->bsp_lapic_id) {
            continue;
        }

        char *stack = page_alloc_ptr(AP_STACK_ORDER);
        if (stack == nullptr) {
            break;
        }
        ap_stack_base[id] = (uint64_t)(stack + (PAGE_SIZE << AP_STACK_ORDER));

        info->extra_argument = id++;

        __atomic_store_n(&info->goto_address, ap_start, __ATOMIC_RELEASE);
    }
}

static unsigned int limine_cpu_count()
{
    struct limine_mp_response *response = mp_request.response;

    if (response == nullptr) {
        return 0;
    }

    if (response->cpu_count > MAX_CPUS) {
        return MAX_CPUS;
    }
    return response->cpu_count;
}

static inline uint64_t limine_memory_map(struct phys_mem_range *ranges)
{
    auto     entries = memmap_request.response->entries;
    uint64_t size    = 0;
    for (uint64_t i = 0; i < memmap_request.response->entry_count; i++) {
        switch (entries[i]->type) {
        case LIMINE_MEMMAP_USABLE:
            ranges[size].type = PHYS_MEM_USABLE;
            break;
        case LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE:
            ranges[size].type = PHYS_MEM_BOOTLOADER_RECLAIMABLE;
            break;
        default:
            continue;
        }
        ranges[size].base   = entries[i]->base;
        ranges[size].length = entries[i]->length;
        size++;
    }
    return size;
}

void boot_entry()
{
    if (!LIMINE_BASE_REVISION_SUPPORTED(limine_base_revision)) {
        cpu_halt();
    }

    struct phys_mem_range ranges[64];

    struct init_param init_param = {
        .cpu_num       = limine_cpu_count(),
        .hhdm_offset   = hhdm_request.response->offset,
        .ranges        = ranges,
        .ranges_size   = limine_memory_map(ranges),
        .physical_base = exe_addr.response->physical_base,
    };

    kmain_start(&init_param);
    aps_start();
    kmain();
}
