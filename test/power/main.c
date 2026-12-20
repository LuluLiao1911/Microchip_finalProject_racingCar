#include "system.h"
#include "pins.h"
#include "battery.h"

static void motors_off(void)
{
    PIN_STBY = 0;
    PIN_PWMA = 0;
    PIN_PWMB = 0;
}

static void full_speed(uint8_t forward)
{
    motors_off();
    PIN_AIN1 = forward;
    PIN_AIN2 = !forward;
    PIN_BIN1 = forward;
    PIN_BIN2 = !forward;
    PIN_PWMA = 1;
    PIN_PWMB = 1;
    PIN_STBY = 1;
}

int main(void)
{
    system_init();
    motors_off();
    //
    // Blink the RA5 status LED for 1.5 seconds at power-on.
    for (uint8_t i = 0; i < 6; ++i) {
        PIN_LED_STATUS = !PIN_LED_STATUS;
        __delay_ms(250);
    }

    dbg_printf("H4 START\n");
    //
    battery_init();
    dbg_printf("BOOT NODE=%d\n", NODE_ID);
    uint32_t sample_time = millis(), phase_time = 0;
    uint8_t phases = 0, low = 0;
    uint16_t mv = battery_mv();
    for (;;) {
        uint32_t now = millis();
        if ((uint32_t)(now - sample_time) >= 20u) {
            sample_time = now;
            mv = battery_mv();
            if (mv < 6800u) {
                motors_off();
                phases = 0;
                if (!low) dbg_printf("LOW BATTERY\n");
                low = 1;
            } else {
                low = 0;
            }
        }
        int16_t key = dbg_getc();
        if (key == 'b') {
            dbg_printf("VBAT=%u.%02uV\n", (unsigned)(mv / 1000u),
                       (unsigned)((mv % 1000u) / 10u));
        } else if (key == 's') {
            motors_off();
            phases = 0;
            dbg_printf("STOP\n");
        } else if (key == 'f' && phases == 0 && mv >= 6800u) {
            phases = 40;
            phase_time = now;
            full_speed(1);
        }
        if (phases && (uint32_t)(now - phase_time) >= 1000u) {
            phase_time = now;
            if (--phases) {
                full_speed((phases & 1u) == 0);
            } else {
                motors_off();
                dbg_printf("DONE 20\n");
            }
        }
    }
}
