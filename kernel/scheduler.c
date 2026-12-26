#include "scheduler.h"

#include <arch/cpu.h>

#include "kmalloc.h"
#include "list.h"
#include "pagetable.h"
#include "panic.h"
#include "process.h"
#include "spinlock.h"
#include "thread.h"

#include <stdint.h>

struct list     runq;
struct spinlock rqlock;

void scheduler_init()
{
    list_init(&runq);
    spinlock_init(&rqlock);
}

void scheduler_add(struct thread *thread)
{
    uint64_t flags = spinlock_lock(&rqlock);
    list_add_tail(&runq, &thread->node);
    spinlock_unlock(&rqlock, flags);
}

void scheduler_wakeup(struct thread *thread)
{
    while (__atomic_load_n(&thread->on_cpu, __ATOMIC_ACQUIRE))
        cpu_relax();

    thread->state = READY;
    scheduler_add(thread);
}

void scheduler_finish()
{
    struct thread *prev   = CURRENT_CPU->prev_thread;
    bool           zombie = prev->state == ZOMBIE;

    __atomic_store_n(&prev->on_cpu, 0, __ATOMIC_RELEASE);
    __spinlock_unlock(&rqlock);

    if (zombie)
        thread_destroy(prev);
}

void scheduler_schedule()
{
    struct cpu    *cpu  = CURRENT_CPU;
    struct thread *prev = cpu->curr_thread;
    struct thread *next = cpu->idle_thread;

    __spinlock_lock(&rqlock);

    if (prev->state == READY && prev != cpu->idle_thread)
        list_add_tail(&runq, &prev->node);

    if (!list_empty(&runq)) {
        next = list_first_entry(&runq, struct thread, node);
        list_delete(&next->node);
    }

    next->state   = RUNNING;
    next->quantum = 5;

    if (next == prev) {
        __spinlock_unlock(&rqlock);
        return;
    }

    next->on_cpu = 1;

    cpu->curr_thread = next;
    cpu->prev_thread = prev;

    cpu_set_kstack((uint64_t)next->stack + STACK_SIZE);

    pagetable_t pt = kernel_pagetable;
    if (next->process != nullptr)
        pt = next->process->vmspace->pagetable;
    pagetable_switch(pt);

    context_switch(&prev->ctx, &next->ctx);

    scheduler_finish();
}

void scheduler_sleep()
{
    CURRENT_THREAD->state = SLEEP;
    scheduler_schedule();
}

void scheduler_yield()
{
    uint64_t flags = irq_save();

    CURRENT_THREAD->state = READY;
    scheduler_schedule();

    irq_restore(flags);
}

void scheduler_tick()
{
    struct thread *curr_thread = CURRENT_THREAD;

    if (curr_thread == nullptr || curr_thread == CURRENT_CPU->idle_thread)
        return;

    if (--curr_thread->quantum > 0) {
        return;
    }

    scheduler_yield();
}

void scheduler_run()
{
    irq_save();

    struct thread *idle = kmalloc(sizeof(struct thread));
    if (idle == nullptr)
        PANIC("Out of memory when allocating thread idle");

    idle->stack   = nullptr;
    idle->state   = RUNNING;
    idle->on_cpu  = 1;
    idle->process = nullptr;

    struct cpu *cpu  = cpu_current();
    cpu->idle_thread = idle;
    cpu->curr_thread = idle;

    while (true) {
        scheduler_schedule();
        cpu_idle();
    }
}
