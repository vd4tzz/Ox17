#include "pic.h"

#include "idt.h"
#include "instruction.h"

#define PIC_MASTER_COMMAND 0x20
#define PIC_MASTER_DATA    0x21
#define PIC_SLAVE_COMMAND  0xA0
#define PIC_SLAVE_DATA     0xA1

/* Initialization command word 1: start initialization, ICW4 will follow */
#define ICW1_INIT 0x11
/* ICW3 of the master: bit mask of the IRQ line the slave is wired to (2) */
#define ICW3_MASTER_SLAVE_ON_IRQ2 0x04
/* ICW3 of the slave: number of the master IRQ line it is wired to */
#define ICW3_SLAVE_ID 0x02
/* ICW4: 8086 mode */
#define ICW4_8086 0x01

#define PIC_EOI 0x20

/*
 * Wait about 1 microsecond by writing to port 0x80, which no device uses
 * (the BIOS wrote boot progress codes there). Old 8259 chips need this gap
 * between two writes.
 */
static inline void io_wait() { outb(0x80, 0); }

void pic_disable() {
    // Initialization sequence: ICW1 on the command port, then ICW2 (vector
    // base), ICW3 (wiring between the two chips) and ICW4 on the data port
    outb(PIC_MASTER_COMMAND, ICW1_INIT);
    io_wait();
    outb(PIC_SLAVE_COMMAND, ICW1_INIT);
    io_wait();
    outb(PIC_MASTER_DATA, PIC_VECTOR_BASE);
    io_wait();
    outb(PIC_SLAVE_DATA, PIC_VECTOR_BASE + 8);
    io_wait();
    outb(PIC_MASTER_DATA, ICW3_MASTER_SLAVE_ON_IRQ2);
    io_wait();
    outb(PIC_SLAVE_DATA, ICW3_SLAVE_ID);
    io_wait();
    outb(PIC_MASTER_DATA, ICW4_8086);
    io_wait();
    outb(PIC_SLAVE_DATA, ICW4_8086);
    io_wait();

    // After initialization the data port sets the IRQ mask: 1 masks a line
    outb(PIC_MASTER_DATA, 0xFF);
    outb(PIC_SLAVE_DATA, 0xFF);
}

void pic_eoi_master() { outb(PIC_MASTER_COMMAND, PIC_EOI); }
