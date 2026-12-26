#pragma once

#include "thread.h"
#include "vmspace.h"
#include <stddef.h>
#include <stdint.h>

struct process {
    int             pid;
    struct vmspace *vmspace;
    struct thread  *thread;
};

int  process_fork(void);
int  process_exec(const char *path, char *const argv[]);
void process_exit(int code);
int  process_wait(int *status);
