#include <arch/context.h>

#include "trapframe.h"
#include <stdint.h>

/* thread_asm.S */
extern void thread_start(void);
extern void thread_fork_start(void);

/*
 * Initializing stack and arguments for a new thread.
 */
void context_init(struct context *ctx, void (*fn)(void *), void *arg,
                  uint64_t stack_top)
{
    uint64_t *rsp = (uint64_t *)stack_top;

    // Put 'thread_start' function on stack for running 'thread_start'
    // after ret instruction in 'context_switch'
    *--rsp = (uint64_t)thread_start;

    // Set entry function 'fn' and its arguments to registers.
    // 'thread_start' use them to enter 'fn'.
    *ctx = (struct context){
        .rbx = (uint64_t)fn,
        .r12 = (uint64_t)arg,
        .rsp = (uint64_t)rsp,
    };
}

/*
 * Initializing stack for a new thread creating for fork.
 */
void context_fork_init(struct context *child, uint64_t child_stack_top,
                       uint64_t parent_stack_top)
{
    struct trapframe *parent_frame = (struct trapframe *)parent_stack_top - 1;
    struct trapframe *child_frame  = (struct trapframe *)child_stack_top - 1;

    // copy frame
    *child_frame = *parent_frame;

    // fork returns 0 in the child and the child's pid in the parent,
    // so the caller checks the return value to know which one it is.
    child_frame->rax = 0;

    uint64_t *rsp = (uint64_t *)child_frame;

    // Put 'thread_fork_start' function on stack for running 'thread_fork_start'
    // after ret instruction in 'context_switch'
    *--rsp = (uint64_t)thread_fork_start;

    *child = (struct context){
        .rsp = (uint64_t)rsp,
    };
}
