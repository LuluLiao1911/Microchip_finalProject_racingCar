/* H8 manual checks 1-4. UART keys: i = inputs, l = LED sequence. */
#include "input.h"
#include "led.h"
#include "system.h"
#include "pins.h"
#include "protocol.h"

#define COLOR_STEP_MS 2000u
static const uint8_t colors[] = {COLOR_GREEN, COLOR_YELLOW, COLOR_PURPLE, COLOR_WHITE};
#define COLOR_COUNT (sizeof colors / sizeof colors[0])

int main(void)
{
    system_init();
    input_init();
    led_init();
    dbg_printf("JOY SELFTEST NODE=%u  i=inputs l=lights\n", (unsigned)NODE_ID);
    uint8_t next_color = COLOR_COUNT;
    uint8_t lights_running = 0;
    uint32_t last_color = 0;

    for (;;) {
        input_task();
        int16_t key = dbg_getc();
        uint32_t now = millis();
        if (key == 'i') {
            uint16_t x = adc_read(ADC_CH_AN0);
            uint16_t y = adc_read(ADC_CH_AN1);
            dbg_printf("X=%u Y=%u T=%d S=%d presses=%u\n",
                       (unsigned)x, (unsigned)y, (int)input_throttle(),
                       (int)input_steer(), (unsigned)input_item_presses());
        }
        if (key == 'l') {
            next_color = 0;
            lights_running = 1;
            last_color = now - COLOR_STEP_MS;
        }
        if (lights_running && (uint32_t)(now - last_color) >= COLOR_STEP_MS) {
            last_color = now;
            if (next_color < COLOR_COUNT) {
                led_show(colors[next_color++], 0);
            } else {
                led_show(COLOR_OFF, 0);
                lights_running = 0;
            }
        }
        led_task();
    }
}
