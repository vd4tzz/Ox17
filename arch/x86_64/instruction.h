#pragma once

#include <stdint.h>

/* Operand of lgdt and lidt: size - 1 and address of the table */
struct desc_ptr {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

/*
 * Run cpuid for leaf `leaf` and subleaf `subleaf`. Leaves without
 * subleaves ignore `subleaf`.
 */
static inline void cpuid(uint32_t  leaf,
                         uint32_t  subleaf,
                         uint32_t *eax,
                         uint32_t *ebx,
                         uint32_t *ecx,
                         uint32_t *edx) {
    asm volatile("cpuid"
                 : "=a"(*eax), "=b"(*ebx), "=c"(*ecx), "=d"(*edx)
                 : "a"(leaf), "c"(subleaf));
}

/* Read Model Specific Register `msr` */
static inline uint64_t rdmsr(uint32_t msr) {
    uint32_t low, high;

    asm volatile("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
    return ((uint64_t)high << 32) | low;
}

/* Write `value` to Model Specific Register `msr` */
static inline void wrmsr(uint32_t msr, uint64_t value) {
    asm volatile("wrmsr"
                 :
                 : "c"(msr), "a"((uint32_t)value), "d"((uint32_t)(value >> 32))
                 : "memory");
}

/* Write a byte to I/O port `port` */
static inline void outb(uint16_t port, uint8_t value) {
    asm volatile("outb %0, %1" : : "a"(value), "Nd"(port) : "memory");
}

/* Read a byte from I/O port `port` */
static inline uint8_t inb(uint16_t port) {
    uint8_t value;

    asm volatile("inb %1, %0" : "=a"(value) : "Nd"(port) : "memory");
    return value;
}

/* Load the GDT register */
static inline void lgdt(const struct desc_ptr *ptr) {
    asm volatile("lgdt %0" : : "m"(*ptr) : "memory");
}

/* Load the IDT register */
static inline void lidt(const struct desc_ptr *ptr) {
    asm volatile("lidt %0" : : "m"(*ptr) : "memory");
}

/* Load the task register with the TSS selector `selector` */
static inline void ltr(uint16_t selector) {
    asm volatile("ltr %0" : : "r"(selector) : "memory");
}

/* Disable maskable interrupts on the calling CPU */
static inline void cli() { asm volatile("cli" : : : "memory"); }

/* Enable maskable interrupts on the calling CPU */
static inline void sti() { asm volatile("sti" : : : "memory"); }

/* Sleep until the next interrupt */
static inline void hlt() { asm volatile("hlt" : : : "memory"); }

static inline void pause() { asm volatile("pause" : : : "memory"); }

static inline void invlpg(uintptr_t va)
{
    asm volatile("invlpg (%0)" :: "r"(va) : "memory");
}

static inline void write_cr3(uintptr_t ta)
{
    asm volatile("mov %0, %%cr3" : : "r"(ta) : "memory");
}
