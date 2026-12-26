#pragma once

#include "thread.h"

void scheduler_add(struct thread *thread);
void scheduler_wakeup(struct thread *thread);
void scheduler_sleep();
void scheduler_run();
void scheduler_init();
void scheduler_schedule();
void scheduler_yield();
void scheduler_tick();
