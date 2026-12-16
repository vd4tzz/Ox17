#include "panic.h"
#include <arch/cpu.h>
#include <kernel/kprintf.h>
#include <stdarg.h>

volatile uint32_t cpu_panic = PANIC_NONE;

void panic(const char *fmt, ...)
{
    irq_save();

    uint32_t expected = PANIC_NONE;
    if (!__atomic_compare_exchange_n(&cpu_panic, &expected, cpu_id(), false,
                                     __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        cpu_halt();
    }

    stop_other_cpus();

    kprintf(LOG_ERROR "panic on cpu %u\n", cpu_id());

    va_list args;
    va_start(args, fmt);
    vkprintf(fmt, args);
    va_end(args);

    cpu_halt();
}
