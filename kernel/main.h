#pragma once

extern unsigned int cpu_count;

void kmain_start(unsigned int count);

void kmain_ap_start(unsigned int id);

[[noreturn]]
void kmain();
