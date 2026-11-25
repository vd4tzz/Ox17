#pragma once


/* 0x00..0x1F: CPU exceptions, fixed by the CPU */
#define EXCEPTION_COUNT      32
#define VECTOR_NMI           2
#define VECTOR_DOUBLE_FAULT  8
#define VECTOR_MACHINE_CHECK 18

#define PIC_VECTOR_BASE            0x20
#define VECTOR_PIC_SPURIOUS_MASTER (PIC_VECTOR_BASE + 7)
#define VECTOR_PIC_SPURIOUS_SLAVE  (PIC_VECTOR_BASE + 15)

/* Local APIC timer */
#define VECTOR_LAPIC_TIMER 0x30

/*
 * Vector the Local APIC raises when an interrupt goes away before the CPU
 * takes it. Such an interrupt takes no end of interrupt.
 */
#define VECTOR_LAPIC_SPURIOUS 0xFF

#ifndef __ASSEMBLER__

void idt_init();

void idt_load();

#endif
