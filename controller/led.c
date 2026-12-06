/* H8 common-cathode RGB LED. */
#include "led.h"
#include "system.h"
#include "pins.h"
#include "protocol.h"

static uint8_t color, frequency, lit;
static uint32_t phase_start;

static void display(uint8_t rgb)
{
    PIN_OUT1 = (rgb & COLOR_RED) != 0;
    PIN_OUT2 = (rgb & COLOR_GREEN) != 0;
    PIN_OUT3 = (rgb & COLOR_BLUE) != 0;
}

void led_init(void)
{
    color = COLOR_OFF;
    frequency = 0;
    lit = 0;
    display(COLOR_OFF);
}

void led_show(uint8_t new_color, uint8_t blink_hz)
{
    if (color == new_color && frequency == blink_hz) {
        return;
    }
    color = new_color;
    frequency = blink_hz;
    lit = 1;
    phase_start = millis();
    display(color);
}

void led_task(void)
{
    if (frequency) {
        uint16_t half_period = 500u / frequency;
        uint32_t now = millis();
        if ((uint32_t)(now - phase_start) >= half_period) {
            phase_start = now;
            lit = !lit;
            display(lit ? color : COLOR_OFF);
        }
    }
}
