#include "limine.h"

#include <arch/cpu.h>
#include <kernel/main.h>
#include <stdint.h>

/*
 * Requests to Limine. The bootloader looks for them between the start and
 * end markers; the linker script keeps the three sections together.
 */
[[gnu::used, gnu::section(".limine_requests_start")]]
static volatile uint64_t limine_requests_start[] = LIMINE_REQUESTS_START_MARKER;

[[gnu::used, gnu::section(".limine_requests")]]
static volatile uint64_t limine_base_revision[] = LIMINE_BASE_REVISION(6);

/*
 * Asks Limine to bring the application processors into long mode and park
 * them
 */
[[gnu::used, gnu::section(".limine_requests")]]
static volatile struct limine_mp_request mp_request = {
    .id       = LIMINE_MP_REQUEST_ID,
    .revision = 0,
    // Enable x2APIC on every CPU if the machine has it; the kernel checks
    // and enables it itself as well
    .flags = LIMINE_MP_REQUEST_X86_64_X2APIC,
};

[[gnu::used, gnu::section(".limine_requests_end")]]
static volatile uint64_t limine_requests_end[] = LIMINE_REQUESTS_END_MARKER;

/*
 * Limine jumps here on an application processor, with interrupts off, the
 * page tables of the bootstrap processor and a stack of its own.
 *
 * That stack lies in bootloader reclaimable memory: before the kernel
 * reclaims it, each CPU has to move to a kernel stack.
 */
static void ap_entry(struct limine_mp_info *info) {
    kmain_ap_start((unsigned int)info->extra_argument);
    kmain();
}

/* Number of CPUs the kernel will run */
static unsigned int limine_cpu_count() {
    struct limine_mp_response *response = mp_request.response;

    // No response: only the bootstrap processor runs
    if (response == nullptr) {
        return 1;
    }

    if (response->cpu_count > MAX_CPUS) {
        return MAX_CPUS;
    }
    return response->cpu_count;
}

/*
 * Start the application processors. They get numbers 1, 2, ... in the
 * order Limine lists them (0 is the bootstrap processor); CPUs numbered
 * MAX_CPUS or more are left parked. Returns without waiting for the
 * started CPUs to run.
 */
static void aps_start() {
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

        info->extra_argument = id++;

        // The CPU starts as soon as it sees goto_address change. The
        // release store makes everything written before it visible first:
        // extra_argument and all the state kmain_start() set up.
        __atomic_store_n(&info->goto_address, ap_entry, __ATOMIC_RELEASE);
    }
}

/* Entry point Limine bootloader jump to */
void boot_entry() {
    if (!LIMINE_BASE_REVISION_SUPPORTED(limine_base_revision)) {
        cpu_halt();
    }

    kmain_start(limine_cpu_count());
    aps_start();
    kmain();
}
