#pragma once
#include <arch/x86_64/gdt.h>
#include <arch/x86_64/idt.h>
#include <arch/x86_64/instruction.h>
#include <stdint.h>

#define MAX_CPUS 32

#define CURRENT_CPU     (cpu_current())
#define CURRENT_THREAD  (cpu_current()->curr_thread)
#define CURRENT_PROCESS (cpu_current()->curr_thread->process)

struct cpu {
    // The address of struct cpu is stored in the GS base (IA32_GS_BASE).
    // To get that address we would use 'mov rax, gs:[0]',
    // but gs:[0] does not return the GS base itself:
    // it returns the value stored at that address,
    // which is the first field of struct cpu.
    // Therefore self pointer holds the address of its own struct cpu,
    // so reading gs:[0] gives that address.
    // self must stay the first field, at offset 0.
    struct cpu    *self;
    uint64_t       kstack;
    uint64_t       ustack;
    uint32_t       id;
    struct thread *curr_thread;
    struct thread *idle_thread;
    struct thread *prev_thread;

    // arch-dependent fields //
    uint32_t   lapicid;
    struct gdt gdt;
    struct tss tss;
    uint64_t   ticks;
    uint8_t    flags;
};

void cpu_init();

void cpu_ap_init(unsigned int id);

void cpu_idle();

void cpu_halt();

uint32_t cpu_id();

struct cpu *cpu_current();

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

void cpu_set_kstack(uint64_t stack);
