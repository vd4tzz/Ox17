#include "pit.h"

#include "instruction.h"

#include <stdint.h>

/* Input clock of the PIT, the same on every PC */
#define PIT_FREQUENCY 1193182

#define PIT_CHANNEL2 0x42
#define PIT_COMMAND  0x43

/* Command: channel 2, low byte then high byte, mode 0, binary counting */
#define PIT_CMD_CHANNEL2_MODE0 0xB0

/*
 * Port 0x61 (system control port B):
 *   bit 0 = gate of channel 2: counting runs only while it is 1
 *   bit 1 = connects channel 2 to the speaker
 *   bit 5 = output of channel 2 (read only)
 */
#define PORT_B         0x61
#define PORT_B_GATE2   (1 << 0)
#define PORT_B_SPEAKER (1 << 1)
#define PORT_B_OUT2    (1 << 5)

/*
 * Wait 'ms' milliseconds.
 * Used for calibrate other timer like local apic.
 */
void pit_wait_ms(unsigned int ms) {
    // PIT_FREQUENCY means the counter decreases PIT_FREQUENCY times in 1 second.
    // To wait `ms` milliseconds (less than 1 second), we calculate the count
    // corresponding to `ms`.
    // Ex:
    //  1s   -> 1193182
    //  10ms -> 10ms * 1193182
    uint16_t count = PIT_FREQUENCY * ms / 1000;

    // Gate on so the channel counts, speaker off so nothing beeps
    uint8_t port_b = inb(PORT_B);
    outb(PORT_B, (port_b & ~PORT_B_SPEAKER) | PORT_B_GATE2);

    // In mode 0 writing the command drives the output low; it goes high
    // once the counter, loaded with `count`, reaches 0
    outb(PIT_COMMAND, PIT_CMD_CHANNEL2_MODE0);
    outb(PIT_CHANNEL2, count & 0xFF);
    outb(PIT_CHANNEL2, count >> 8);

    while ((inb(PORT_B) & PORT_B_OUT2) == 0) {
    }
}
