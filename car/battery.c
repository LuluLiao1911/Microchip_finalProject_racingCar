#include "battery.h"
#include "system.h"

#define SAMPLES 8u
static uint16_t readings[SAMPLES];
static uint16_t total;
static uint8_t next_sample;

void battery_init(void)
{
    total = 0;
    next_sample = 0;
    for (uint8_t i = 0; i < SAMPLES; ++i) {
        readings[i] = adc_read(2);
        total += readings[i];
    }
}

uint16_t battery_mv(void)
{
    total -= readings[next_sample];
    readings[next_sample] = adc_read(2);
    total += readings[next_sample];
    next_sample = (next_sample + 1u) % SAMPLES;
    return (uint16_t)((uint32_t)total * 15000UL / (1023UL * SAMPLES));
}
