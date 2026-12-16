#pragma once

#include <arch/x86_64/instruction.h>
#include <stdint.h>

#define MAX_CPUS 32

struct cpu;

void cpu_init();

void cpu_ap_init(unsigned int id);

[[noreturn]]
void cpu_idle();

[[noreturn]]
void cpu_halt();

uint32_t cpu_id();

void cpu_tick();

void stop_other_cpus();

/* Interrupt enable flag of rflags */
#define RFLAGS_IF (1 << 9)

static inline uint64_t irq_save()
{
    uint64_t flags;

    asm volatile("pushfq\n\t"
                 "popq %0\n\t"
                 "cli"
                 : "=r"(flags)
                 :
                 : "memory");
    return flags;
}

static inline void irq_restore(uint64_t flags)
{
    if (flags & RFLAGS_IF) {
        sti();
    }
}

static inline void cpu_relax() { pause(); }
