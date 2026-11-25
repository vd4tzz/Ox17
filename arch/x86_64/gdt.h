#pragma once

#include <stdint.h>

/*
 * Segment selectors: byte offset of the descriptor in the GDT.
 *
 * The order is fixed by SYSCALL/SYSRET, which take two bases from the
 * STAR MSR instead of reading selectors by name:
 *   SYSCALL: kernel code = base, kernel data = base + 8
 *   SYSRET (64-bit): user data = base + 8, user code = base + 16
 * So STAR gets kernel base 0x08 and user base 0x10.
 */
#define GDT_KERNEL_CODE 0x08
#define GDT_KERNEL_DATA 0x10
#define GDT_USER_DATA   0x18
#define GDT_USER_CODE   0x20
#define GDT_TSS         0x28

/* Requested privilege level bits of a selector; user selectors need ring 3 */
#define SELECTOR_RPL_USER 3

/* Interrupt Stack Table slots (1..7; 0 in an IDT gate means "no IST") */
#define IST_DOUBLE_FAULT  1
#define IST_NMI           2
#define IST_MACHINE_CHECK 3
#define IST_COUNT         3

#define IST_STACK_SIZE 8192

/*
 * null, kernel code, kernel data, user data, user code,
 * TSS (a system descriptor takes 2 slots)
 */
#define GDT_ENTRIES 7

/* 64-bit Task State Segment (Intel SDM Vol. 3A, "Task Management in 64-bit Mode") */
struct tss {
    uint32_t reserved0;
    uint64_t rsp[3]; /* stack loaded on a switch from a lower ring */
    uint64_t reserved1;
    uint64_t ist[7]; /* ist[0] is IST slot 1 */
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iopb; /* I/O bitmap offset; >= TSS limit means no bitmap */
} __attribute__((packed));

static_assert(sizeof(struct tss) == 104);

struct gdt {
    uint64_t entries[GDT_ENTRIES];
} __attribute__((aligned(16)));

void gdt_init_load(struct gdt *gdt, struct tss *tss, unsigned int id);
