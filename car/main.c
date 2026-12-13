#include "system.h"
#include "protocol.h"
#include "drive.h"
#include "battery.h"
#include "fx.h"

#if !UART_STUB || FREE_DRIVE
#error Build this bench program with UART_STUB=1 and FREE_DRIVE=0
#endif

static int8_t throttle, steer;
static uint8_t state, sending = 1, timed_run;
static uint32_t last_ctrl, last_sample, loop_max, run_start;
static uint16_t mv;
static uint8_t old_color = 255, old_rate;

static void motion(int8_t t, int8_t s)
{
    sending = 1;
    timed_run = 0;
    throttle = t;
    steer = s;
}

static void input(int16_t key, uint32_t now)
{
    switch (key) {
    case '0': case '1': case '2': case '3':
        state = (uint8_t)(key - (int)'0');
        motion(0, 0);
        break;
    case 'w': motion(60, 0); break;
    case 's': motion(-60, 0); break;
    case 'a': motion(0, -60); break;
    case 'd': motion(0, 60); break;
    case ' ': motion(0, 0); drive_stop(); break;
    case 'q': sending = 0; timed_run = 0; break;
    case 't':
        if (state == RACE_RUNNING) {
            motion(100, 0);
            timed_run = 1;
            run_start = now;
        }
        break;
    case 'm': dbg_printf("MAX_LOOP=%lu ms VBAT=%u mV\n",
                         (unsigned long)loop_max, (unsigned)mv); break;
    }
}

int main(void)
{
    system_init();
    drive_init();
    battery_init();
    fx_init();
    mv = battery_mv();
    dbg_printf("CAR%d SELFTEST RF=STUB RFID=NONE VBAT=%u mV\n",
               NODE_ID, (unsigned)mv);
    uint32_t previous = millis();
    last_ctrl = last_sample = previous;
    uint8_t driving = 0;
    for (;;) {
        uint32_t now = millis();
        uint32_t elapsed = now - previous;
        previous = now;
        if (elapsed > loop_max) loop_max = elapsed;
        input(dbg_getc(), now);
        if (now - last_sample >= CTRL_TX_PERIOD_MS) {
            last_sample = now;
            mv = battery_mv();
            if (sending) last_ctrl = now;
        }
        if (timed_run && now - run_start >= 2000u) {
            motion(0, 0);
            drive_stop();
        }
        uint8_t lost = now - last_ctrl >= CAR_CTRL_TIMEOUT_MS;
        uint8_t enable = state == RACE_RUNNING && !lost && mv >= 6800u;
        if (enable) {
            uint32_t cap = (uint32_t)PWM_CAP_NORMAL * VBAT_REF_MV / mv;
            drive_set_cap((uint8_t)(cap > 100u ? 100u : cap));
            drive_set(throttle, steer);
        } else if (driving) {
            drive_stop();
            if (lost) dbg_printf("CTRL LOST dt=%lu ms\n", (unsigned long)(now-last_ctrl));
        }
        driving = enable;
        uint8_t color;
        uint8_t rate = 0;

        if (lost) {
            color = COLOR_WHITE;
            rate = 4;
        }
        else if (state == RACE_COUNTDOWN) {
            color = COLOR_RED;
        }
        else if (state == RACE_RUNNING) {
            color = COLOR_OFF;
        }
        else {
            // RACE_IDLE 或 RACE_FINISHED
            color = COLOR_BLUE;
        }

        if (color != old_color || rate != old_rate) {
            fx_show(color, rate);
            old_color = color;
            old_rate = rate;
        }
        drive_task();
        fx_task();
    }
}
