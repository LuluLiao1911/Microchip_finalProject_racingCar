/* H9 panel bench test. UART: g = start lights, t = time a 16-char write. */
#include "system.h"
#include "protocol.h"
#include "pins.h"
#include "lcd.h"
#include "lights.h"

#define SECOND_MS 1000u
#define LCD_WIDTH 16u
#define TIMING_WRITES 32u

static const uint8_t countdown[] = {
    LIGHT_RED1,
    LIGHT_RED1 | LIGHT_RED2,
    LIGHT_RED1 | LIGHT_RED2 | LIGHT_RED3,
    LIGHT_GREEN
};
#define STEPS (sizeof countdown / sizeof countdown[0])

static uint8_t step = STEPS;
static uint32_t last_step;
static char counter_line[] = "               0";

static void advance_counter(void)
{
    /* Right-aligned decimal counter; always overwrite exactly 16 columns. */
    for (uint8_t i = LCD_WIDTH; i > 0; i--) {
        char *digit = &counter_line[i - 1];
        if (*digit != '9') {
            *digit = *digit == ' ' ? '1' : *digit + 1;
            break;
        }
        *digit = '0';
    }
    lcd_print_at(1, 0, counter_line);
}

static void lights_task(uint32_t now)
{
    if (step < STEPS && (uint32_t)(now - last_step) >= COUNTDOWN_STEP_MS) {
        uint32_t interval = now - last_step;
        last_step = now;
        lights_set(countdown[step]);
        step++;
        dbg_printf("LIGHT %u dt=%lu ms\n", (unsigned)step, (unsigned long)interval);
    }
}

static void button_task(uint32_t now)
{
    static uint8_t held;
    static uint32_t last_low;
    if (g_in1_edge) {
        g_in1_edge = 0;
        last_low = now;
        if (!held) {
            held = 1;
            dbg_printf("START\n");
        }
    }
    if (!PIN_IN1) {
        last_low = now;
    } else if ((uint32_t)(now - last_low) >= BTN_DEBOUNCE_MS) {
        held = 0;
    }
}

int main(void)
{
    system_init();
    lights_init();
    lcd_init();
    lcd_print_at(0, 0, "PIC KART v1");
    lcd_print_at(1, 0, counter_line);
    dbg_printf("PANEL SELFTEST  g=lights t=LCD timing\n");
    uint32_t last_count = millis();
    uint32_t sum_ms = 0;
    uint8_t remaining = 0;
    for (;;) {
        uint32_t now = millis();
        int16_t key = dbg_getc();
        if (key == 'g') {
            lights_set(0);
            step = 0;
            last_step = now;
        } else if (key == 't' && remaining == 0) {
            remaining = TIMING_WRITES;
            sum_ms = 0;
        }
        button_task(now);
        lights_task(now);
        if ((uint32_t)(now - last_count) >= SECOND_MS) {
            last_count += SECOND_MS;
            advance_counter();
        }
        if (remaining) {
            /* Only the LCD call is timed. Run one sample per main-loop pass. */
            uint32_t start = millis();
            lcd_print_at(1, 0, counter_line);
            uint32_t elapsed = millis() - start;
            sum_ms += elapsed;
            if (--remaining == 0) {
                dbg_printf("LCD 16 chars: last=%lu ms mean=%lu us\n",
                           (unsigned long)elapsed,
                           (unsigned long)(sum_ms * 1000u / TIMING_WRITES));
            }
        }
    }
}
