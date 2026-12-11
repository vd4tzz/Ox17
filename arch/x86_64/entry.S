.text

.globl boot_start
boot_start:

    movq boot_stack_base(%rip), %rsp
    call boot_entry

    jmp hang


.globl ap_start

/* ap_start(limine_mp_info *info) */
ap_start:
    movq 24(%rdi), %rax              /* info->extra_argument, the CPU id */
    leaq ap_stack_base(%rip), %rcx
    movq (%rcx,%rax,8), %rsp         /* ap_stack_base[id] */
    call ap_entry                    /* rdi still holds info */


hang:
    cli
    hlt
    jmp hang
