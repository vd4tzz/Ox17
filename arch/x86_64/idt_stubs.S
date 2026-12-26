#include "idt.h"

/*
 * Entry points of the CPU exceptions (vectors 0..31) and of the other
 * interrupts the kernel takes.
 *
 * The CPU pushes ss, rsp, rflags, cs, rip and, for some vectors, an error
 * code, then jumps to the handler in the gate. When the CPU pushes no
 * error code, the stub pushes 0 in its place so every frame has the same
 * layout. Then it pushes its vector number and jumps to exception_common.
 */
.macro EXCEPTION_STUB vector, has_error_code
exception_stub_\vector:
.if \has_error_code == 0
    pushq $0
.endif
    pushq $\vector
    jmp exception_common
.endm

/* Interrupt that pushes no error code, reached through a global label */
.macro INTERRUPT_STUB name, vector
.globl \name
\name:
    pushq $0
    pushq $\vector
    jmp exception_common
.endm

.text

EXCEPTION_STUB 0,  0 /* divide error */
EXCEPTION_STUB 1,  0 /* debug */
EXCEPTION_STUB 2,  0 /* non-maskable interrupt */
EXCEPTION_STUB 3,  0 /* breakpoint */
EXCEPTION_STUB 4,  0 /* overflow */
EXCEPTION_STUB 5,  0 /* bound range exceeded */
EXCEPTION_STUB 6,  0 /* invalid opcode */
EXCEPTION_STUB 7,  0 /* device not available */
EXCEPTION_STUB 8,  1 /* double fault, error code always 0 */
EXCEPTION_STUB 9,  0 /* coprocessor segment overrun, not used since 486 */
EXCEPTION_STUB 10, 1 /* invalid Task State Segment */
EXCEPTION_STUB 11, 1 /* segment not present */
EXCEPTION_STUB 12, 1 /* stack segment fault */
EXCEPTION_STUB 13, 1 /* general protection fault */
EXCEPTION_STUB 14, 1 /* page fault */
EXCEPTION_STUB 15, 0 /* reserved */
EXCEPTION_STUB 16, 0 /* x87 floating point error */
EXCEPTION_STUB 17, 1 /* alignment check */
EXCEPTION_STUB 18, 0 /* machine check */
EXCEPTION_STUB 19, 0 /* SIMD floating point exception */
EXCEPTION_STUB 20, 0 /* virtualization exception */
EXCEPTION_STUB 21, 1 /* control protection exception */
EXCEPTION_STUB 22, 0 /* reserved */
EXCEPTION_STUB 23, 0 /* reserved */
EXCEPTION_STUB 24, 0 /* reserved */
EXCEPTION_STUB 25, 0 /* reserved */
EXCEPTION_STUB 26, 0 /* reserved */
EXCEPTION_STUB 27, 0 /* reserved */
EXCEPTION_STUB 28, 0 /* hypervisor injection exception (AMD) */
EXCEPTION_STUB 29, 1 /* VMM communication exception (AMD) */
EXCEPTION_STUB 30, 1 /* security exception (AMD) */
EXCEPTION_STUB 31, 0 /* reserved */

INTERRUPT_STUB pic_spurious_master_stub, VECTOR_PIC_SPURIOUS_MASTER
INTERRUPT_STUB pic_spurious_slave_stub,  VECTOR_PIC_SPURIOUS_SLAVE
INTERRUPT_STUB lapic_timer_stub,         VECTOR_LAPIC_TIMER

/*
 * Spurious interrupt of the Local APIC: nothing to do and, unlike every
 * other Local APIC interrupt, no end of interrupt to send.
 */
.globl lapic_spurious_stub
lapic_spurious_stub:
    iretq

/*
 * Save the general registers, call interrupt_handler(frame), restore them
 * and return to the interrupted code.
 *
 * Stack alignment: the CPU aligned rsp to 16 bytes before pushing 5
 * values; the stub pushed 2 and this code pushes 15, 22 values in all, a
 * multiple of 16 bytes. So rsp is 16-byte aligned at the call, as the
 * System V ABI requires.
 */
exception_common:
    /*
     * Check first 2 bit in cs saved on stack (CPL).
     *  00 = interrupt occur in kernel space, then swap gs.
     *  11 = interrupt occur in user space.
     */
    testb $3, 24(%rsp)
    jz 1f
    swapgs
1:
    pushq %rax
    pushq %rbx
    pushq %rcx
    pushq %rdx
    pushq %rsi
    pushq %rdi
    pushq %rbp
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r11
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15

    cld                 /* the ABI requires the direction flag clear */
    movq %rsp, %rdi     /* frame = start of the saved registers */
    call interrupt_handler

    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %r11
    popq %r10
    popq %r9
    popq %r8
    popq %rbp
    popq %rdi
    popq %rsi
    popq %rdx
    popq %rcx
    popq %rbx
    popq %rax
    addq $16, %rsp      /* drop vector and error code */

    testb $3, 8(%rsp)
    jz 1f
    swapgs
1:
    iretq

/* Stub addresses indexed by vector, read by idt_init() */
.section .rodata
.balign 8
.globl exception_stubs
exception_stubs:
.irp vector, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
    .quad exception_stub_\vector
.endr
.irp vector, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31
    .quad exception_stub_\vector
.endr
