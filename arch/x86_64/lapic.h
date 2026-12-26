#pragma once

#include <stdint.h>

/* Time between two timer interrupts */
#define LAPIC_TIMER_PERIOD_MS 10

uint32_t lapic_init();
void     lapic_timer_calibrate();
void     lapic_timer_start();
void     lapic_eoi();
uint32_t lapic_id();
void     lapic_send_nmi_others();
void     lapic_send_nmi(uint32_t id);
