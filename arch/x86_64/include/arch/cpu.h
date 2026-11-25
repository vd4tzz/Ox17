#pragma once

/* Upper bound on CPUs the kernel runs on; CPUs past it are never started */
#define MAX_CPUS 32

struct cpu;

void cpu_init();

void cpu_init_ap(unsigned int id);

[[noreturn]]
void cpu_idle();

[[noreturn]]
void cpu_halt();

struct cpu *cpu_current();

void cpu_tick();
