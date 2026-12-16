#include "idt.h"

#include "gdt.h"
#include "instruction.h"
#include "lapic.h"
#include "pic.h"

#include <arch/cpu.h>
#include <kernel/panic.h>
#include <stdint.h>

/*
 * Gate descriptor (one 16-byte IDT entry):
 *
 *  127                               96 95                                64
 * +------------------------------------+------------------------------------+
 * |              reserved              |               offset               |
 * |                                    |               63:32                |
 * +------------------------------------+------------------------------------+
 *
 *  63        48 47  46 45 44  43  40 39 35 34 32 31        16 15         0
 * +------------+---+-----+---+------+-----+-----+------------+------------+
 * |   offset   | P | DPL | 0 | type |  0  | IST |  selector  |   offset   |
 * |   31:16    |   |     |   |      |     |     |            |    15:0    |
 * +------------+---+-----+---+------+-----+-----+------------+------------+
 *
 * offset    Address of the handler, split in three parts.
 *
 * selector  Code segment the handler runs in; the CPU loads it into cs.
 *
 * IST       Interrupt Stack Table slot.
 *             0 = keep the current stack, or take rsp0 .. rsp2 from the
 *                 TSS when the interrupt comes from a less privileged ring.
 *             1 .. 7 = always switch to that IST slot of the TSS, even
 *                 from ring 0.
 *
 * type      0xE = interrupt gate: the CPU clears IF on entry, so no
 *                 maskable interrupt arrives before the handler ends.
 *           0xF = trap gate: IF is left unchanged.
 *
 * DPL       Least privileged ring allowed to raise the vector with int n
 *           or int3 (CPL <= DPL, else general protection fault). Exceptions
 *           and hardware interrupts ignore it.
 *
 * P         Present
 *             0 = the vector raises a segment not present fault.
 *             1 = gate is valid.
 *
 * On entry the CPU aligns rsp down to 16 bytes, then pushes ss, rsp,
 * rflags, cs, rip and, for some exceptions, an error code.
 */
#define GATE_TYPE_INTERRUPT 0xE
#define GATE_DPL(n)         ((n) << 5)
#define GATE_P_PRESENT      (1 << 7)

struct gate {
    uint16_t offset_low; /* offset 15:0 */
    uint16_t selector;
    uint8_t  ist;         /* bits 2:0; bits 7:3 must be 0 */
    uint8_t  attributes;  /* type, DPL, P */
    uint16_t offset_mid;  /* offset 31:16 */
    uint32_t offset_high; /* offset 63:32 */
    uint32_t reserved;
} __attribute__((packed));

static_assert(sizeof(struct gate) == 16);

#define IDT_ENTRIES 256

struct idt {
    struct gate gates[IDT_ENTRIES];
} __attribute__((aligned(16)));

/*
 * Stack after exception_common in idt_stubs.S has saved the general
 * registers: the last register pushed is at the lowest address.
 */
struct interrupt_frame {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t vector;
    uint64_t error_code; /* 0 when the CPU pushes none */
    uint64_t rip, cs, rflags, rsp, ss;
};

/* Entry points from idt_stubs.S, indexed by vector */
extern const uint64_t exception_stubs[EXCEPTION_COUNT];

/* Entry points of the other interrupts, also from idt_stubs.S */
extern char pic_spurious_master_stub[];
extern char pic_spurious_slave_stub[];
extern char lapic_timer_stub[];
extern char lapic_spurious_stub[];

static struct idt idt;

static void idt_set_gate(struct idt *idt, int vector, uint64_t handler)
{
    struct gate *gate = &idt->gates[vector];

    gate->offset_low  = handler & 0xFFFF;
    gate->selector    = GDT_KERNEL_CODE;
    gate->ist         = 0;
    gate->attributes  = GATE_P_PRESENT | GATE_DPL(0) | GATE_TYPE_INTERRUPT;
    gate->offset_mid  = (handler >> 16) & 0xFFFF;
    gate->offset_high = handler >> 32;
    gate->reserved    = 0;
}

void idt_init()
{
    for (int vector = 0; vector < EXCEPTION_COUNT; vector++) {
        idt_set_gate(&idt, vector, exception_stubs[vector]);
    }

    // These can arrive while the current stack is unusable: a double fault
    // after a kernel stack overflow, a non-maskable interrupt or machine
    // check in the middle of a stack switch. Give them stacks of their own.
    idt.gates[VECTOR_DOUBLE_FAULT].ist  = IST_DOUBLE_FAULT;
    idt.gates[VECTOR_NMI].ist           = IST_NMI;
    idt.gates[VECTOR_MACHINE_CHECK].ist = IST_MACHINE_CHECK;

    idt_set_gate(&idt, VECTOR_PIC_SPURIOUS_MASTER,
                 (uint64_t)pic_spurious_master_stub);
    idt_set_gate(&idt, VECTOR_PIC_SPURIOUS_SLAVE,
                 (uint64_t)pic_spurious_slave_stub);
    idt_set_gate(&idt, VECTOR_LAPIC_TIMER, (uint64_t)lapic_timer_stub);
    idt_set_gate(&idt, VECTOR_LAPIC_SPURIOUS, (uint64_t)lapic_spurious_stub);
}

void idt_load()
{
    struct desc_ptr ptr = {
        .limit = sizeof(idt.gates) - 1,
        .base  = (uint64_t)idt.gates,
    };

    lidt(&ptr);
}

/* Called by exception_common in idt_stubs.S for every vector but 0xFF */
void interrupt_handler(struct interrupt_frame *frame)
{
    switch (frame->vector) {
    case VECTOR_NMI:
        if (panicking()) {
            cpu_halt();
        }
        panic("unexpected NMI\n");
        return;

    case VECTOR_LAPIC_TIMER:
        lapic_eoi();
        return;

    case VECTOR_PIC_SPURIOUS_MASTER:
        // Every PIC line is masked, so this is spurious: no end of
        // interrupt
        return;

    case VECTOR_PIC_SPURIOUS_SLAVE:
        pic_eoi_master();
        return;

    default:
        // A CPU exception. Nothing can print yet: stop here so a debugger
        // can inspect *frame
        for (;;) {
            cli();
            hlt();
        }
    }
}
