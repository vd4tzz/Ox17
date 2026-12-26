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
#define MSR_LSTAR   0xC0000082
#define MSR_STAR    0xC0000081
#define MSR_SFMASK  0xC0000084

static struct cpu cpus[MAX_CPUS];
static uint32_t   cpu_num = 0;

// syscall_entry.S
extern void syscall_entry(void);

void syscall_enable();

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

    syscall_enable();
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

void cpu_idle() { asm volatile("sti\n\thlt\n\tcli" : : : "memory"); }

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

/*
 * Turn on and setup for syscall instruction.
 */
void syscall_enable()
{
    // set bit 0 (SCE - Syscall Enable) of EFER register
    uint64_t efer = rdmsr(MSR_EFER);
    wrmsr(MSR_EFER, efer | 1);

    // write address of syscall_entry to LSTAR register.
    // CPU use LSTAR register to jump to syscall_entry function
    // when performing syscall instruction.
    wrmsr(MSR_LSTAR, (uint64_t)syscall_entry);

    // STAR register holds the base selectors for CS and SS.
    // bits 32-47, syscall: CS = base, SS = base + 8.
    // bits 48-63, sysretq: SS = base + 8, CS = base + 16.
    // Base for sysretq is kernel data because user data and
    // user code come right after it in GDT. OR 3 for ring 3.
    wrmsr(MSR_STAR, (((uint64_t)GDT_KERNEL_DATA | 3) << 48)
                        | ((uint64_t)GDT_KERNEL_CODE << 32));

    // Mask apply to rflag register when entering to syscall.
    // Here set bit 9 to turn off interrupt.
    wrmsr(MSR_SFMASK, 1 << 9);
}

void cpu_set_kstack(uint64_t stack)
{
    struct cpu *cpu = CURRENT_CPU;
    cpu->tss.rsp[0] = stack;
    cpu->kstack     = stack;
}
