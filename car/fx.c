#include "fx.h"
#include "pins.h"
#include "protocol.h"
#include "system.h"

static uint8_t color, visible, beeping, beeps_left;
static uint16_t half_period;
static uint32_t light_time, beep_time;

static void render(uint8_t bits)
{
    PIN_OUT1 = (bits & COLOR_RED) != 0;
    PIN_OUT2 = (bits & COLOR_GREEN) != 0;
    PIN_OUT3 = (bits & COLOR_BLUE) != 0;
}

void fx_show(uint8_t bits, uint8_t blink_hz)
{
    color = bits & COLOR_WHITE;
    visible = 1;
    half_period = blink_hz ? 500u / blink_hz : 0u;
    light_time = millis();
    render(color);
}

void fx_beep(uint8_t times)
{
    beeps_left = times;
    beeping = times != 0;
    beep_time = millis();
    PIN_OUT4 = beeping;
}

void fx_init(void)
{
    fx_show(COLOR_OFF, 0);
    fx_beep(0);
}

void fx_task(void)
{
    uint32_t now = millis();
    if (half_period && (uint32_t)(now - light_time) >= half_period) {
        light_time += half_period;
        visible = !visible;
        render(visible ? color : COLOR_OFF);
    }
    if (beeps_left && (uint32_t)(now - beep_time) >= 100u) {
        beep_time += 100u;
        if (beeping) --beeps_left;
        beeping = !beeping && beeps_left != 0;
        PIN_OUT4 = beeping;
    }
}
