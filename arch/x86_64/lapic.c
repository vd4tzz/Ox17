#include "lapic.h"

#include "idt.h"
#include "instruction.h"
#include "pit.h"

#include <arch/cpu.h>
#include <stdint.h>

/* CPUID leaf 1, ECX bit 21: the CPU has x2APIC */
#define CPUID_1_ECX_X2APIC (1u << 21)

/*
 * IA32_APIC_BASE:
 *   EXTD (bit 10) = x2APIC mode
 *   EN   (bit 11) = Local APIC enabled
 * x2APIC mode can only be entered from enabled xAPIC mode, so EN has to be
 * set by itself before EXTD.
 */
#define MSR_APIC_BASE  0x1B
#define APIC_BASE_EXTD (1 << 10)
#define APIC_BASE_EN   (1 << 11)

/* x2APIC registers: MSR 0x800 + (xAPIC register offset >> 4) */
#define MSR_X2APIC_EOI           0x80B
#define MSR_X2APIC_SPURIOUS      0x80F
#define MSR_X2APIC_LVT_TIMER     0x832
#define MSR_X2APIC_INITIAL_COUNT 0x838
#define MSR_X2APIC_CURRENT_COUNT 0x839
#define MSR_X2APIC_DIVIDE        0x83E

/*
 * Spurious interrupt vector register: bits 7:0 vector, bit 8 software
 * enable. The Local APIC delivers no interrupt while bit 8 is 0.
 */
#define SPURIOUS_ENABLE (1 << 8)

/*
 * LVT timer register: bits 7:0 vector, bit 16 masked, bits 18:17 mode
 * (00 one-shot, 01 periodic, 10 TSC deadline).
 */
#define LVT_MASKED         (1 << 16)
#define LVT_TIMER_PERIODIC (1 << 17)

/* Divide configuration 0b0011: the timer counts at its clock / 16 */
#define DIVIDE_BY_16 0x3

/*
 * Ticks in LAPIC_TIMER_PERIOD_MS. Set by the bootstrap processor
 * before it starts the others, read by every CPU in lapic_timer_start().
 */
static uint32_t lapic_timer_ticks;

uint32_t lapic_init()
{
    uint32_t eax, ebx, ecx, edx;

    cpuid(1, 0, &eax, &ebx, &ecx, &edx);
    if ((ecx & CPUID_1_ECX_X2APIC) == 0) {
        // The kernel only drives the Local APIC in x2APIC mode
        cpu_halt();
    }

    uint64_t base = rdmsr(MSR_APIC_BASE);
    if ((base & APIC_BASE_EN) == 0) {
        base |= APIC_BASE_EN;
        wrmsr(MSR_APIC_BASE, base);
    }
    if ((base & APIC_BASE_EXTD) == 0) {
        base |= APIC_BASE_EXTD;
        wrmsr(MSR_APIC_BASE, base);
    }

    // Software-enable the Local APIC so it delivers interrupts to the cpu.
    // Simultaneously, set the vector number for spurious interrupt.
    wrmsr(MSR_X2APIC_SPURIOUS, SPURIOUS_ENABLE | VECTOR_LAPIC_SPURIOUS);

    return lapic_id();
}

/*
 * Measure, against the PIT, how many Local APIC timer ticks pass in
 * LAPIC_TIMER_PERIOD_MS, and store it in lapic_timer_ticks
 */
void lapic_timer_calibrate()
{
    wrmsr(MSR_X2APIC_DIVIDE, DIVIDE_BY_16);
    wrmsr(MSR_X2APIC_LVT_TIMER, LVT_MASKED);

    // init counter
    wrmsr(MSR_X2APIC_INITIAL_COUNT, UINT32_MAX);

    // wait LAPIC_TIMER_PERIOD_MS (10 ms)
    pit_wait_ms(LAPIC_TIMER_PERIOD_MS);

    // get counter after LAPIC_TIMER_PERIOD_MS
    uint32_t current = rdmsr(MSR_X2APIC_CURRENT_COUNT);

    // An initial count of 0 stops the timer
    wrmsr(MSR_X2APIC_INITIAL_COUNT, 0);

    lapic_timer_ticks = UINT32_MAX - current;
}

void lapic_timer_start()
{
    wrmsr(MSR_X2APIC_DIVIDE, DIVIDE_BY_16);
    wrmsr(MSR_X2APIC_LVT_TIMER, LVT_TIMER_PERIODIC | VECTOR_LAPIC_TIMER);
    wrmsr(MSR_X2APIC_INITIAL_COUNT, lapic_timer_ticks);
}

void lapic_eoi() { wrmsr(MSR_X2APIC_EOI, 0); }

#define X2APIC_ICR 0x830

/*
 * Send NMI to other cpus excluding self
 *
 * Delivery mode         (bits 8 - 10) : 0x4 (NMI)
 * Level                 (bits 14)     : 0x1
 * Destination Shorthand (bits 18 - 19): 0x3 (All excluding self)
 */
void lapic_send_nmi_others()
{
    // (0x4 << 8 | 0x1 << 14 | 0x3 << 18) -> 0xC4400
    wrmsr(X2APIC_ICR, 0xC4400);
}

#define MSR_X2APIC_ID 0x802

/*
 * x2APIC ID of the calling CPU.
 *
 * rdmsr(MSR_X2APIC_ID) returns the local APIC ID in 64 bits, but
 * the upper 32 bits are reserved. The ICR destination field is
 * also 32 bits wide.
 */
uint32_t lapic_id() { return (uint32_t)rdmsr(MSR_X2APIC_ID); }

/*
 * Send an NMI to the CPU whose x2APIC ID is `id`.
 *
 * Destination           (bits 32 - 63): id
 * Delivery mode         (bits 8 - 10) : 0x4 (NMI)
 * Level                 (bits 14)     : 0x1
 * Destination Shorthand (bits 18 - 19): 0x0 (No shorthand)
 */
void lapic_send_nmi(uint32_t id)
{
    wrmsr(X2APIC_ICR, ((uint64_t)id << 32) | (0x4 << 8) | (0x1 << 14));
}
