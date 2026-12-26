#include "thread.h"

#include <arch/cpu.h>

#include "kmalloc.h"
#include "page_alloc.h"
#include "scheduler.h"
#include <stdint.h>

struct thread *thread_alloc(void)
{
    struct thread *t = kmalloc(sizeof(struct thread));
    if (t == nullptr)
        return nullptr;

    // 16KiB stack
    t->stack = page_alloc_ptr(2);
    if (t->stack == nullptr) {
        kfree(t);
        return nullptr;
    }

    t->state   = READY;
    t->on_cpu  = 0;
    t->process = nullptr;

    return t;
}

struct thread *thread_create(void (*fn)(void *arg), void *arg)
{
    struct thread *t = thread_alloc();
    if (t == nullptr)
        return nullptr;

    context_init(&t->ctx, fn, arg, (uint64_t)t->stack + STACK_SIZE);

    return t;
}

void thread_exit()
{
    irq_save();
    CURRENT_THREAD->state = ZOMBIE;
    scheduler_schedule();
}

void thread_destroy(struct thread *thread)
{
    page_free_ptr(thread->stack);
    kfree(thread);
}
