#include <arch/cpu.h>

#include "gdt.h"
#include "idt.h"
#include "instruction.h"
#include "lapic.h"
#include "pic.h"

#include <kernel/panic.h>

#include <stdint.h>

void no_execute_init();

#define MSR_GS_BASE 0xC0000101
#define MSR_EFER    0xC0000080

struct cpu {
    // The address of struct cpu is stored in the GS base (IA32_GS_BASE).
    // To get that address we would use 'mov rax, gs:[0]',
    // but gs:[0] does not return the GS base itself:
    // it returns the value stored at that address,
    // which is the first field of struct cpu.
    // Therefore self pointer holds the address of its own struct cpu,
    // so reading gs:[0] gives that address.
    // self must stay the first field, at offset 0.
    struct cpu *self;
    uint32_t    id;
    uint32_t    lapicid;
    struct gdt  gdt;
    struct tss  tss;
    uint64_t    ticks;
    uint8_t     flags;
};

static struct cpu cpus[MAX_CPUS];
static uint32_t   cpu_num = 0;

/*
 * Mark `cpu` as online.
 *
 * An online CPU has finished its setup and can safely take an NMI.
 * Since online flag can be read by other cpu so it must be stored by
 * atomic instruction.
 */
static inline void set_online(struct cpu *cpu)
{
    __atomic_store_n(&cpu->flags, 1, __ATOMIC_SEQ_CST);
}

static inline bool online(struct cpu *cpu)
{
    return (__atomic_load_n(&cpu->flags, __ATOMIC_SEQ_CST) & 1) == 1;
}

static void cpu_setup(uint32_t id)
{
    struct cpu *cpu = &cpus[id];

    gdt_init_load(&cpu->gdt, &cpu->tss, id);
    idt_load();
    no_execute_init();

    cpu->self    = cpu;
    cpu->id      = id;
    cpu->lapicid = lapic_init();

    // write address of cpu struct to gs base register
    wrmsr(MSR_GS_BASE, (uint64_t)cpu);

    __atomic_fetch_add(&cpu_num, 1, __ATOMIC_SEQ_CST);
    set_online(cpu);
    if (panicking()) {
        cpu_halt();
    }
}

void cpu_init()
{
    pic_disable();
    idt_init();

    cpu_setup(0);

    lapic_timer_calibrate();
    lapic_timer_start();
}

void cpu_ap_init(uint32_t id)
{
    cpu_setup(id);
    lapic_timer_start();
}

void cpu_idle()
{
    for (;;) {
        sti();
        hlt();
    }
}

void cpu_halt()
{
    for (;;) {
        cli();
        hlt();
    }
}

static inline struct cpu *cpu_current()
{
    struct cpu *cpu;

    asm volatile("movq %%gs:0, %0" : "=r"(cpu));
    return cpu;
}

uint32_t cpu_id() { return cpu_current()->id; }

/*
 * Turn on No-eXecute (AMD's name), also called Execute Disable (Intel's name).
 * This cpu feature used for preventing execution code in a page
 * by set bit 63 of PTE mapping to the page.
 *
 * Halt if cpu does not support.
 */
void no_execute_init()
{
    uint32_t eax, ebx, ecx, edx;
    cpuid(0x80000001, 0, &eax, &ebx, &ecx, &edx);
    if ((edx >> 20 & 1) == 1) {
        uint64_t efer = rdmsr(MSR_EFER);
        wrmsr(MSR_EFER, efer | 1UL << 11);
    } else {
        cpu_halt();
    }
}

/*
 * Stop other cpus (excluding self)
 *
 * Using lapic send NMI interupt to other online cpu.
 */
void stop_other_cpus()
{
    unsigned int self = cpu_current()->id;
    for (unsigned int i = 0; i < MAX_CPUS; i++) {
        struct cpu *cpu = &cpus[i];

        if (i == self || !online(cpu))
            continue;

        lapic_send_nmi(cpu->lapicid);
    }
}
