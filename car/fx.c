/* H6：車燈與主動式蜂鳴器，時間基準由 S1 提供。 */
#include "fx.h"
#include "../common/pins.h"
#include "../common/protocol.h"
#include "../common/system.h"

#define BEEP_PHASE_MS 100u

static uint8_t led_color;
static uint8_t led_hz;
static uint32_t led_start_ms;
static uint16_t beep_phases;
static uint32_t beep_start_ms;

static void set_led(uint8_t color)
{
    PIN_OUT1 = (color & COLOR_RED) != 0;
    PIN_OUT2 = (color & COLOR_GREEN) != 0;
    PIN_OUT3 = (color & COLOR_BLUE) != 0;
}

void fx_init(void)
{
    led_color = COLOR_OFF;
    led_hz = 0;
    beep_phases = 0;
    set_led(COLOR_OFF);
    PIN_OUT4 = 0;
}

void fx_show(uint8_t color, uint8_t blink_hz)
{
    if (led_color != color || led_hz != blink_hz) {
        led_color = color;
        led_hz = blink_hz;
        led_start_ms = millis();
    }
}

void fx_beep(uint8_t times)
{
    beep_phases = times != 0 ? 2u * times - 1u : 0;
    beep_start_ms = millis();
    PIN_OUT4 = times != 0;
}

void fx_task(void)
{
    uint32_t now = millis();
    uint8_t color = led_color;

    if (led_hz != 0) {
        uint32_t elapsed = now - led_start_ms;
        /* 每個完整週期依 hz 推進，8 Hz 的明暗半週期為 63/62 ms。 */
        uint16_t phase = (uint16_t)((elapsed % 1000u) * led_hz % 1000u);
        if (phase >= 500u) {
            color = COLOR_OFF;
        }
    }
    set_led(color);

    if (beep_phases != 0) {
        uint32_t phase = (uint32_t)(now - beep_start_ms) / BEEP_PHASE_MS;
        if (phase >= beep_phases) {
            beep_phases = 0;
        }
        PIN_OUT4 = beep_phases != 0 && (phase & 1u) == 0;
    }
}
