#include <kernel/main.h>

#include "kprintf.h"
#include <arch/cpu.h>
#include <drivers/serial.h>

unsigned int cpu_count;

void kmain_start(unsigned int count) {
    if (serial_init()) {
        console_register(&serial_console);
    }
    cpu_count = count;
    cpu_init();
}

void kmain_ap_start(unsigned int id) { cpu_init_ap(id); }

void kmain() {
    kprintf("alo");
    cpu_idle();
}
