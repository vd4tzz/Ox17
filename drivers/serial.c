#include <drivers/serial.h>

#include <arch/machine.h>

/*
 * This driver is only for x86/x64.
 * At the current, inb(), outb() is used through instruction.h of x86/64.
 * Maybe in the future, there will be redesigned and reorganized so that
 * this driver does not depend directly on inb() and outb().
 */

#define PORT_COM1 0x3F8

/* Register ports of COM1 */
#define REG_DATA             (PORT_COM1 + 0)
#define REG_DIVISOR_LOW      (PORT_COM1 + 0)
#define REG_INTERRUPT_ENABLE (PORT_COM1 + 1)
#define REG_DIVISOR_HIGH     (PORT_COM1 + 1)
#define REG_FIFO_CONTROL     (PORT_COM1 + 2)
#define REG_LINE_CONTROL     (PORT_COM1 + 3)
#define REG_MODEM_CONTROL    (PORT_COM1 + 4)
#define REG_LINE_STATUS      (PORT_COM1 + 5)

/* Line Control Register */
#define LCR_WORD_LENGTH_8 0x03 /* 8 data bits; with no parity and 1 stop bit */
#define LCR_DLAB          0x80 /* Divisor Latch Access Bit */

/* FIFO Control Register */
#define FCR_ENABLE         0x01 /* Enable both FIFOs */
#define FCR_CLEAR_RECEIVE  0x02 /* Empty the receive FIFO */
#define FCR_CLEAR_TRANSMIT 0x04 /* Empty the transmit FIFO */
#define FCR_TRIGGER_14     0xC0 /* Receive interrupt once 14 bytes are queued */

/* Modem Control Register */
#define MCR_DTR      0x01 /* Data Terminal Ready */
#define MCR_RTS      0x02 /* Request To Send */
#define MCR_OUT1     0x04 /* Output 1, unused on PCs */
#define MCR_OUT2     0x08 /* Output 2: connects the chip's interrupt line */
#define MCR_LOOPBACK 0x10 /* Feed the transmitter into the receiver */

/* Line Status Register */
#define LSR_THRE 0x20 /* Transmitter Holding Register Empty */

/* 115200 baud: the PC UART clock divided by 16, divided by 1 */
#define BAUD_DIVISOR 1

/* Any byte works; this one has both 0 and 1 bits in each half */
#define LOOPBACK_TEST_BYTE 0xAE

/*
 * Set up COM1 for polled output at 115200 baud, 8 data bits, no parity and
 * 1 stop bit. Returns false if no UART answers on COM1: a byte sent in
 * loopback mode did not come back.
 */
bool serial_init() {
    // Output is polled, so the chip must never raise an interrupt
    outb(REG_INTERRUPT_ENABLE, 0x00);

    // While DLAB is set, offsets 0 and 1 hold the divisor instead
    outb(REG_LINE_CONTROL, LCR_DLAB);
    outb(REG_DIVISOR_LOW, BAUD_DIVISOR & 0xFF);
    outb(REG_DIVISOR_HIGH, BAUD_DIVISOR >> 8);

    // Writing the frame format also clears DLAB
    outb(REG_LINE_CONTROL, LCR_WORD_LENGTH_8);

    outb(REG_FIFO_CONTROL,
         FCR_ENABLE | FCR_CLEAR_RECEIVE | FCR_CLEAR_TRANSMIT | FCR_TRIGGER_14);

    // Send a byte to the chip itself and check it comes back
    outb(REG_MODEM_CONTROL, MCR_RTS | MCR_OUT1 | MCR_OUT2 | MCR_LOOPBACK);
    outb(REG_DATA, LOOPBACK_TEST_BYTE);
    if (inb(REG_DATA) != LOOPBACK_TEST_BYTE) {
        return false;
    }

    // Leave loopback mode: bytes go out on the line again
    outb(REG_MODEM_CONTROL, MCR_DTR | MCR_RTS | MCR_OUT2);
    return true;
}

/* Send byte `c`, waiting until the chip can take it */
void serial_putc(char c) {
    while ((inb(REG_LINE_STATUS) & LSR_THRE) == 0) {
        cpu_relax();
    }
    outb(REG_DATA, c);
}

/*
 * Send the `length` bytes at `s`. Each "\n" goes out as "\r\n": terminals
 * need the carriage return to go back to the start of the line.
 */
void serial_write(const char *s, size_t length) {
    for (size_t i = 0; i < length; i++) {
        if (s[i] == '\n') {
            serial_putc('\r');
        }
        serial_putc(s[i]);
    }
}

/* COM1 as a console; register it after serial_init() succeeds */
const struct console serial_console = {
    .name  = "serial",
    .write = serial_write,
};
