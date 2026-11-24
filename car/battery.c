/* H4：AN2 讀取 VBAT / 3，ADC 以 5 V 為參考。 */
#include "battery.h"
#include "../common/system.h"

#define BATTERY_ADC_CHANNEL 2u
#define BATTERY_SAMPLES 8u
#define BATTERY_LOW_MV 6800u

static uint16_t samples[BATTERY_SAMPLES];
static uint16_t sample_sum;
static uint8_t next_sample;
static uint8_t low_reported;

void battery_init(void)
{
    sample_sum = 0;
    next_sample = 0;
    low_reported = 0;
    for (uint8_t i = 0; i < BATTERY_SAMPLES; ++i) {
        samples[i] = adc_read(BATTERY_ADC_CHANNEL);
        sample_sum += samples[i];
    }
}

uint16_t battery_mv(void)
{
    sample_sum -= samples[next_sample];
    samples[next_sample] = adc_read(BATTERY_ADC_CHANNEL);
    sample_sum += samples[next_sample];
    next_sample = (next_sample + 1u) % BATTERY_SAMPLES;

    uint16_t mv = (uint16_t)((uint32_t)sample_sum * 15000u /
                            (BATTERY_SAMPLES * 1023u));
    if (mv < BATTERY_LOW_MV && !low_reported) {
        dbg_printf("LOW BATTERY\n");
    }
    low_reported = mv < BATTERY_LOW_MV;
    return mv;
}
