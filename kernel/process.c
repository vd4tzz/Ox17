#include "process.h"
#include "arch/cpu.h"
#include "kernel/thread.h"
#include "kmalloc.h"
#include "scheduler.h"

static int pid_counter = 1;

static int next_pid(void)
{
    return __atomic_fetch_add(&pid_counter, 1, __ATOMIC_RELAXED);
}

int process_fork(void)
{
    struct process *curr_proc = CURRENT_PROCESS;

    struct process *child = kmalloc(sizeof(struct process));
    if (child == nullptr)
        return -1;

    struct thread *thread = thread_alloc();
    if (thread == nullptr) {
        kfree(child);
        return -1;
    }
    thread->process = child;

    child->vmspace = vmspace_copy(curr_proc->vmspace);
    if (child->vmspace == nullptr) {
        kfree(child);
        thread_destroy(thread);
        return -1;
    }

    int pid       = next_pid();
    child->pid    = pid;
    child->thread = thread;

    context_fork_init(&thread->ctx, (uint64_t)thread->stack + STACK_SIZE,
                      (uint64_t)CURRENT_THREAD->stack + STACK_SIZE);
    scheduler_add(thread);

    return pid;
}
