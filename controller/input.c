/* H8 JOY: centre calibration, axis scaling and item-button debounce. */
#include "input.h"
#include "system.h"
#include "pins.h"
#include "protocol.h"

#define CALIBRATION_MS 500u
#define ADC_FULL_SCALE 1023u
/* Adjust for the mounted joystick so that forward and right are positive. */
#define THROTTLE_CHANNEL ADC_CH_AN1
#define STEER_CHANNEL    ADC_CH_AN0
#define THROTTLE_SIGN    1
#define STEER_SIGN       (-1)  /* Mounted joystick: raw X decreases to the right. */

static uint16_t throttle_center, steer_center;
static uint8_t presses, button_armed;
static uint32_t last_low_ms;

void input_init(void)
{
    uint32_t throttle_sum = 0, steer_sum = 0;
    uint16_t samples = 0;
    uint32_t start = millis();
    uint32_t last_sample = start - 1u;

    while ((uint32_t)(millis() - start) < CALIBRATION_MS) {
        uint32_t now = millis();
        if (now != last_sample) {
            last_sample = now;
            throttle_sum += adc_read(THROTTLE_CHANNEL);
            steer_sum += adc_read(STEER_CHANNEL);
            samples++;
        }
    }
    throttle_center = (uint16_t)(throttle_sum / samples);
    steer_center = (uint16_t)(steer_sum / samples);
    presses = 0;
    g_in2_edge = 0;
    button_armed = PIN_IN2;
    last_low_ms = millis();
}

static int8_t scale_axis(uint16_t raw, uint16_t center)
{
    int32_t delta = (int32_t)raw - center;
    if (delta == 0) {
        return 0;
    }
    uint16_t span = delta > 0 ? ADC_FULL_SCALE - center : center;
    return (int8_t)(delta * 100 / span);
}

int8_t input_throttle(void)
{
    return THROTTLE_SIGN * scale_axis(adc_read(THROTTLE_CHANNEL), throttle_center);
}

int8_t input_steer(void)
{
    return STEER_SIGN * scale_axis(adc_read(STEER_CHANNEL), steer_center);
}

uint8_t input_item_presses(void)
{
    return presses;
}

void input_task(void)
{
    /* Take the ISR flag and its 32-bit timestamp together on the 8-bit PIC. */
    if (g_in2_edge) {
        uint8_t gie = INTCONbits.GIE;
        do {
            INTCONbits.GIE = 0;
        } while (INTCONbits.GIE);
        last_low_ms = g_in2_ms;
        g_in2_edge = 0;
        INTCONbits.GIE = gie;
        if (button_armed) {
            presses++;
            button_armed = 0;
        }
    }
    if (!button_armed) {
        uint32_t now = millis();
        if (!PIN_IN2) {
            last_low_ms = now;
        } else if ((uint32_t)(now - last_low_ms) >= BTN_DEBOUNCE_MS) {
            button_armed = 1;
        }
    }
}
