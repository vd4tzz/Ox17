#include <arch/cpu.h>

#include "gdt.h"
#include "idt.h"
#include "instruction.h"
#include "lapic.h"
#include "pic.h"

#include <stdint.h>

void no_execute_init();

/* Model Specific Register holding the base address used by gs: accesses */
#define MSR_GS_BASE 0xC0000101
#define MSR_EFER    0xC0000080

/*
 * The GS base of each CPU points to its own struct cpu, so code reads the
 * struct of the CPU it runs on through gs.
 */
struct cpu {
    // The address of struct cpu is stored in the GS base (IA32_GS_BASE).
    // To get that address we would use 'mov rax, gs:[0]',
    // but gs:[0] does not return the GS base itself:
    // it returns the value stored at that address,
    // which is the first field of struct cpu.
    // Therefore self pointer holds the address of its own struct cpu,
    // so reading gs:[0] gives that address.
    // self must stay the first field, at offset 0.
    struct cpu  *self;
    unsigned int id;
    struct gdt   gdt;
    struct tss   tss;
    uint64_t     ticks;
};

static struct cpu cpus[MAX_CPUS];

/*
 * Part of the setup every CPU does on itself: load its GDT and TSS, load
 * the shared IDT, enable its Local APIC, then point GS base to its struct
 * cpu. Runs with interrupts disabled.
 */
static void cpu_setup(unsigned int id)
{
    struct cpu *cpu = &cpus[id];

    cpu->self = cpu;
    cpu->id   = id;

    gdt_init_load(&cpu->gdt, &cpu->tss, id);
    idt_load();
    lapic_init();

    wrmsr(MSR_GS_BASE, (uint64_t)cpu);
}

void cpu_init()
{
    pic_disable();
    idt_init();

    cpu_setup(0);

    lapic_timer_calibrate();
    lapic_timer_start();
    no_execute_init();
}

void cpu_ap_init(unsigned int id)
{
    cpu_setup(id);
    lapic_timer_start();
    no_execute_init();
}

void cpu_idle()
{
    for (;;) {
        sti();
        hlt();
    }
}

/* Stop the calling CPU for good, with interrupts disabled */
void cpu_halt()
{
    for (;;) {
        cli();
        hlt();
    }
}

struct cpu *cpu_current()
{
    struct cpu *cpu;

    asm volatile("movq %%gs:0, %0" : "=r"(cpu));
    return cpu;
}

/* Count one Local APIC timer interrupt on the calling CPU */
void cpu_tick() { cpu_current()->ticks++; }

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
