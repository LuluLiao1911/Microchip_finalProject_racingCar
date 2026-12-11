#include "system.h"
#include "drive.h"

unsigned motor_test_left_pct(void);
int motor_test_ramp_level(void);
void motor_test_raw(uint8_t pct);

void motor_test_forward(uint8_t pct);
static uint8_t raw_next;
static uint8_t raw_mode, tracing, cap = 100;
static uint32_t start;
static int previous;
static int digits = -1;
static unsigned number;
static uint32_t typed;

int motor_test_left(void);
int motor_test_right(void);

/* Initial sample plus 25 steps from 100%. Print after stopping so UART
 * traffic cannot delay a ramp step or overflow the 9600-baud TX queue. */
static struct {
    uint16_t ms;
    int8_t left, right;
} samples[26];
static uint8_t capturing, count, sent;
static uint32_t stop_start, last_print;

static void capture(void)
{
    int left = motor_test_left(), right = motor_test_right();
    if (count && samples[count - 1].left == left &&
                 samples[count - 1].right == right) return;
    if (count < 26) {
        samples[count].ms = (uint16_t)(millis() - stop_start);
        samples[count].left = (int8_t)left;
        samples[count].right = (int8_t)right;
        ++count;
    }
    if (!left && !right) {
        capturing = 0;
        dbg_printf("ms,L,R\n");
        last_print = millis();
    }
}

static void show_stop_trace(void)
{
    if (capturing) capture();
    else if (sent < count && (uint32_t)(millis() - last_print) >= 35u) {
        dbg_printf("%u,%d,%d\n", (unsigned)samples[sent].ms,
                   (int)samples[sent].left, (int)samples[sent].right);
        ++sent;
        last_print = millis();
    }
}

static void stop(void)
{
    capturing = count = sent = 0;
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
    uint8_t direct = raw_next;
    raw_next = 0;
    if (key == 'P') { raw_next = 1; return; }
    if (key == ' ') {
        digits = -1;
        raw_mode = tracing = 0;
        if (capturing) return;
        drive_set(0, 0);
        count = sent = 0;
        stop_start = millis();
        capturing = 1;
        capture();
        return;
    }    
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
    capturing = count = sent = 0;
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
        raw_mode = direct;
        tracing = 0;
        uint8_t pct = (uint8_t)((key - '0') * 10);
        if (direct) {
            motor_test_raw(pct);
            dbg_printf("PWM=%u\n", motor_test_left_pct());
        } else {
            motor_test_forward(pct);
            dbg_printf("TARGET=%u\n", (unsigned)(pct > cap ? cap : pct));
        }
        return;
    }
    if (raw_mode) stop();
    switch (key) {
    case 'w': drive_set(30, 0); break;
    case 's': drive_set(-30, 0); break;
    case 'a': drive_set(15, -5); break;
    case 'd': drive_set(-5, 15); break;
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
        show_stop_trace();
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
