#include "gdt.h"
#include "trapframe.h"
#include <arch/cpu.h>

#include <stddef.h>
#include <stdint.h>

static_assert(offsetof(struct cpu, kstack) == 8);
static_assert(offsetof(struct cpu, ustack) == 16);
static_assert((GDT_USER_DATA | SELECTOR_RPL_USER) == 0x1B);
static_assert((GDT_USER_CODE | SELECTOR_RPL_USER) == 0x23);
static_assert(sizeof(struct trapframe) == 176);

void syscall_handler(struct trapframe *frame)
{
    frame->rax = (uint64_t)-1;
}
