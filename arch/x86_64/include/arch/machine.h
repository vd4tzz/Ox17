#pragma once

#include <arch/x86_64/instruction.h>
#include <stdint.h>

/* Interrupt enable flag of rflags */
#define RFLAGS_IF (1 << 9)

/*
 * Disable maskable interrupts on the calling CPU and return the rflags
 * they were disabled from, for irq_restore()
 */
static inline uint64_t irq_save() {
    uint64_t flags;

    asm volatile("pushfq\n\t"
                 "popq %0\n\t"
                 "cli"
                 : "=r"(flags)
                 :
                 : "memory");
    return flags;
}

/*
 * Enable maskable interrupts again if they were enabled in `flags`, the
 * rflags irq_save() returned
 */
static inline void irq_restore(uint64_t flags) {
    if (flags & RFLAGS_IF) {
        sti();
    }
}

static inline void cpu_relax() { pause(); }
