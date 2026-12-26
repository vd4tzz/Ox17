.text

.globl context_switch
/* void context_switch(struct context *old, struct context *new) */
context_switch:
    mov %rbx,  0(%rdi)
    mov %rbp,  8(%rdi)
    mov %r12, 16(%rdi)
    mov %r13, 24(%rdi)
    mov %r14, 32(%rdi)
    mov %r15, 40(%rdi)
    mov %rsp, 48(%rdi)

    mov  0(%rsi), %rbx
    mov  8(%rsi), %rbp
    mov 16(%rsi), %r12
    mov 24(%rsi), %r13
    mov 32(%rsi), %r14
    mov 40(%rsi), %r15
    mov 48(%rsi), %rsp

    ret


.globl thread_start
thread_start:
    call scheduler_finish
    sti
    mov  %r12, %rdi
    call *%rbx
    call thread_exit


.globl thread_fork_start
thread_fork_start:
    call scheduler_finish
    jmp syscall_return
