#pragma once

/* Time between two timer interrupts */
#define LAPIC_TIMER_PERIOD_MS 10

void lapic_init();

void lapic_timer_calibrate();

void lapic_timer_start();

void lapic_eoi();
