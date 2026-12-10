#include "system.h"
#include "drive.h"

unsigned motor_test_left_pct(void);
int motor_test_ramp_level(void);
void motor_test_raw(uint8_t pct);

static uint8_t raw_mode, tracing, cap = 100;
static uint32_t start;
static int previous;
static int digits = -1;
static unsigned number;
static uint32_t typed;

static void stop(void)
{
    raw_mode = tracing = 0;
    drive_stop();
}

static void finish_cap(void)
{
    if (digits > 0 && number <= 100u) {
        stop();
        cap = (uint8_t)number;
        drive_set_cap(cap);
        dbg_printf("CAP=%u\n", (unsigned)cap);
    }
    digits = -1;
}

static void command(char key)
{
    if (digits >= 0) {
        if (key >= '0' && key <= '9') {
            number = number * 10u + (unsigned)(key - '0');
            typed = millis();
            if (++digits == 3) finish_cap();
            return;
        }
        finish_cap();
    }
    if (key == '\r' || key == '\n') return;
    if (key == 'C') {
        digits = 0;
        number = 0;
        typed = millis();
        return;
    }
    if (key == 'x' || key == '0') {
        stop();
        dbg_printf("STOP\n");
        return;
    }
    if (key >= '1' && key <= '9') {
        raw_mode = 1;
        tracing = 0;
        motor_test_raw((uint8_t)((key - '0') * 10));
        dbg_printf("PWM=%u\n", motor_test_left_pct());
        return;
    }
    if (raw_mode) stop();
    switch (key) {
    case 'w': drive_set(100, 0); break;
    case 's': drive_set(-100, 0); break;
    case 'a': drive_set(0, -100); break;
    case 'd': drive_set(0, 100); break;
    case ' ': drive_set(0, 0); break;
    case 'z': drive_set(7, -7); break;
    case 'r':
        stop();
        start = millis();
        previous = -1;
        tracing = 1;
        drive_set(100, 0);
        return;
    default: return;
    }
    tracing = 0;
}

int main(void)
{
    system_init();
    drive_init();
    dbg_printf("H5 MOTOR NODE=%d\n", NODE_ID);
    unsigned last_pct = 0;
    for (;;) {
        int16_t key = dbg_getc();
        if (key >= 0) command((char)key);
        if (digits >= 0 && (uint32_t)(millis() - typed) >= 1500u)
            finish_cap();
        if (!raw_mode) drive_task();
        unsigned pct = motor_test_left_pct();
        if (tracing) {
            int level = motor_test_ramp_level();
            if (level != previous) {
                /* Compact CSV fits 9600 baud: ms,actual left PWM percent. */
                dbg_printf("%u,%u\n", (unsigned)(millis() - start), pct);
                previous = level;
            }
            if (level == cap) tracing = 0;
        } else if (!raw_mode && pct != last_pct && pct == cap) {
            dbg_printf("PWM=%u\n", pct);
        }
        last_pct = pct;
    }
}
